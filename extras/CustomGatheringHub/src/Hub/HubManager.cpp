#include "CustomGatheringHub/HubManager.hpp"

namespace CustomGatheringHub {

HubManager& HubManager::Instance() {
    static HubManager instance;
    return instance;
}

HubManager::HubManager() : objects_(registry_, events_), scenes_(registry_, objects_, events_) {}

HubManager::~HubManager() {
    if (initialized_) {
        Shutdown();
    }
}

ErrorCode HubManager::EnsureGameThread() const noexcept {
    if (!initialized_) {
        return ErrorCode::NotInitialized;
    }
    if (std::this_thread::get_id() != game_thread_id_) {
        return ErrorCode::WrongThread;
    }
    return ErrorCode::Ok;
}

void HubManager::SetError(ErrorCode code, const std::string& msg) {
    last_error_ = msg.empty() ? ErrorCodeToString(code) : msg;
    if (bridge_) {
        bridge_->Log(code == ErrorCode::Ok ? 3 : 1, last_error_.c_str());
    }
}

ErrorCode HubManager::Initialize(const RmHostApi* api) {
    if (initialized_) {
        return ErrorCode::AlreadyInitialized;
    }
    auto bridge = std::make_shared<RelinkHostBridge>();
    ErrorCode ec = bridge->Initialize(api);
    if (ec != ErrorCode::Ok) {
        SetError(ec, std::string("RelinkHostBridge::Initialize failed: ") + ErrorCodeToString(ec));
        return ec;
    }
    return InitializeWithBridge(std::move(bridge));
}

ErrorCode HubManager::InitializeWithBridge(std::shared_ptr<IRelinkBridge> bridge) {
    if (initialized_) {
        return ErrorCode::AlreadyInitialized;
    }
    if (!bridge || !bridge->IsAttached()) {
        SetError(ErrorCode::HostUnavailable, "Cannot initialize HubManager without an attached bridge");
        return ErrorCode::HostUnavailable;
    }

    phase_ = LifecyclePhase::Initializing;
    game_thread_id_ = std::this_thread::get_id();
    events_.SetGameThreadId(game_thread_id_);
    bridge_ = std::move(bridge);
    scenes_.SetBridge(bridge_.get());
    scenes_.SetLifecyclePhase(LifecyclePhase::Running);

    HookCallbacks cbs;
    cbs.on_frame = [this](double dt) { Tick(dt); };
    cbs.on_scene_enter = [this](uint32_t /*area_ptr*/) {
        phase_ = LifecyclePhase::SceneTransition;
        scenes_.SetLifecyclePhase(phase_);
        RefreshSnapshot();
        phase_ = LifecyclePhase::Running;
        scenes_.SetLifecyclePhase(phase_);
        ApplyRuntimeStateChanges();
    };
    cbs.on_scene_change = [this](uint32_t /*area_ptr*/, uint32_t /*kind*/, uint8_t /*loc*/, uint8_t /*sub*/) {
        phase_ = LifecyclePhase::SceneTransition;
        scenes_.SetLifecyclePhase(phase_);
    };

    ErrorCode hook_ec = bridge_->InstallHooks(cbs);
    if (hook_ec != ErrorCode::Ok) {
        bridge_->Shutdown();
        bridge_.reset();
        scenes_.SetBridge(nullptr);
        scenes_.SetLifecyclePhase(LifecyclePhase::Uninitialized);
        events_.ClearGameThreadId();
        phase_ = LifecyclePhase::Uninitialized;
        SetError(hook_ec, std::string("InstallHooks failed: ") + ErrorCodeToString(hook_ec));
        return hook_ec;
    }

    initialized_ = true;
    phase_ = LifecyclePhase::Running;
    was_in_hub_ = false;
    current_hub_id_.clear();
    last_generation_ = 0;
    frame_counter_ = 0;
    last_error_.clear();

    RefreshSnapshot();
    ApplyRuntimeStateChanges();
    return ErrorCode::Ok;
}

void HubManager::Shutdown() {
    if (!initialized_) {
        return;
    }
    phase_ = LifecyclePhase::ShuttingDown;
    scenes_.SetLifecyclePhase(phase_);

    if (!current_hub_id_.empty()) {
        if (Hub* cur = registry_.Get(current_hub_id_)) {
            if (cur->GetConfig().features.event_support) {
                HubEventData ev;
                ev.type = HubEventType::OnHubExit;
                ev.hub_id = cur->GetId();
                ev.scene_id = cur->GetSceneId();
                ev.previous_state = cur->GetState();
                ev.current_state = HubState::Registered;
                ev.timestamp_frame = frame_counter_;
                events_.Dispatch(ev);
            }
        }
        scenes_.MarkSceneUnloadedFromRuntime(current_hub_id_, frame_counter_);
    }

    if (bridge_) {
        bridge_->RemoveHooks();
        bridge_->Shutdown();
        bridge_.reset();
    }

    scenes_.SetBridge(nullptr);
    scenes_.Clear();
    objects_.Clear();
    registry_.Clear();
    events_.Clear();
    events_.ClearGameThreadId();

    snapshot_ = NativeRuntimeSnapshot{};
    was_in_hub_ = false;
    current_hub_id_.clear();
    last_generation_ = 0;
    initialized_ = false;
    phase_ = LifecyclePhase::Uninitialized;
    scenes_.SetLifecyclePhase(phase_);
}

void HubManager::Tick(double /*dt*/) {
    if (EnsureGameThread() != ErrorCode::Ok) {
        return;
    }
    ++frame_counter_;
    RefreshSnapshot();
    ApplyRuntimeStateChanges();
}

void HubManager::RefreshSnapshot() {
    if (!bridge_ || !bridge_->IsAttached()) {
        snapshot_ = NativeRuntimeSnapshot{};
        return;
    }
    NativeRuntimeSnapshot next{};
    ErrorCode ec = bridge_->PollRuntimeSnapshot(next);
    if (ec == ErrorCode::Ok) {
        snapshot_ = next;
    } else {
        snapshot_.valid = false;
        snapshot_.is_gathering_hub = false;
        snapshot_.allow_interaction = false;
    }
}

void HubManager::ApplyRuntimeStateChanges() {
    const bool in_hub_now = snapshot_.valid && snapshot_.is_gathering_hub;
    const bool generation_changed = snapshot_.generation != last_generation_;

    std::string resolved_hub_id;
    if (in_hub_now) {
        if (!scenes_.GetActiveHubId().empty()) {
            Hub* active = registry_.Get(scenes_.GetActiveHubId());
            if (active && active->IsEnabled() &&
                active->GetConfig().scene.carrier_location_id == snapshot_.location_id) {
                resolved_hub_id = active->GetId();
            }
        }
        if (resolved_hub_id.empty()) {
            if (Hub* match = registry_.FindByCarrierLocation(snapshot_.location_id, snapshot_.area_id)) {
                resolved_hub_id = match->GetId();
            }
        }
    }

    // Handle reload/re-enter into the same hub when generation increments.
    if (was_in_hub_ && in_hub_now && generation_changed && !current_hub_id_.empty()) {
        scenes_.MarkSceneUnloadedFromRuntime(current_hub_id_, frame_counter_);
        was_in_hub_ = false;
    }

    if (was_in_hub_ && (!in_hub_now || resolved_hub_id != current_hub_id_)) {
        if (!current_hub_id_.empty()) {
            if (Hub* prev = registry_.Get(current_hub_id_)) {
                if (prev->GetConfig().features.event_support) {
                    HubEventData ev;
                    ev.type = HubEventType::OnHubExit;
                    ev.hub_id = prev->GetId();
                    ev.scene_id = prev->GetSceneId();
                    ev.previous_state = prev->GetState();
                    ev.current_state = HubState::Registered;
                    ev.timestamp_frame = frame_counter_;
                    events_.Dispatch(ev);
                }
            }
            scenes_.MarkSceneUnloadedFromRuntime(current_hub_id_, frame_counter_);
        }
        current_hub_id_.clear();
        was_in_hub_ = false;
    }

    if (in_hub_now && !was_in_hub_) {
        was_in_hub_ = true;
        current_hub_id_ = resolved_hub_id;
        if (!current_hub_id_.empty()) {
            scenes_.MarkSceneLoadedFromRuntime(current_hub_id_, snapshot_.generation, frame_counter_);
            if (Hub* cur = registry_.Get(current_hub_id_)) {
                if (cur->GetConfig().features.event_support) {
                    HubEventData ev;
                    ev.type = HubEventType::OnHubEnter;
                    ev.hub_id = cur->GetId();
                    ev.scene_id = cur->GetSceneId();
                    ev.previous_state = HubState::Loaded;
                    ev.current_state = cur->GetState();
                    ev.timestamp_frame = frame_counter_;
                    events_.Dispatch(ev);
                }
            }
        }
    }

    last_generation_ = snapshot_.generation;
}

Hub* HubManager::GetCurrentHub() noexcept {
    if (EnsureGameThread() != ErrorCode::Ok || current_hub_id_.empty()) {
        return nullptr;
    }
    return registry_.Get(current_hub_id_);
}

Hub* HubManager::GetHub(const std::string& id) noexcept {
    return registry_.Get(id);
}

std::vector<Hub*> HubManager::GetAllHubs() const {
    return registry_.ListAll();
}

bool HubManager::HasHub(const std::string& id) const noexcept {
    return registry_.Exists(id);
}

ErrorCode HubManager::RegisterHub(const HubConfig& config) {
    ErrorCode thread_ec = EnsureGameThread();
    if (thread_ec != ErrorCode::Ok) {
        SetError(thread_ec, ErrorCodeToString(thread_ec));
        return thread_ec;
    }
    auto res = registry_.Register(config);
    if (!res.ok()) {
        SetError(res.error, res.message);
        return res.error;
    }

    Hub* hub = res.value;
    if (hub->GetConfig().features.event_support) {
        HubEventData ev;
        ev.type = HubEventType::OnHubRegistered;
        ev.hub_id = hub->GetId();
        ev.scene_id = hub->GetSceneId();
        ev.previous_state = HubState::Unregistered;
        ev.current_state = HubState::Registered;
        ev.timestamp_frame = frame_counter_;
        events_.Dispatch(ev);
    }
    ApplyRuntimeStateChanges();
    return ErrorCode::Ok;
}

ErrorCode HubManager::RegisterHubFromJson(const std::string& json_text, std::string* out_id) {
    ErrorCode thread_ec = EnsureGameThread();
    if (thread_ec != ErrorCode::Ok) {
        SetError(thread_ec, ErrorCodeToString(thread_ec));
        return thread_ec;
    }
    auto parsed = ParseHubConfigJson(json_text);
    if (!parsed.ok()) {
        SetError(parsed.error, parsed.message);
        return parsed.error;
    }
    if (out_id) *out_id = parsed.value.id;
    return RegisterHub(parsed.value);
}

ErrorCode HubManager::RegisterHubFromFile(const std::string& file_path, std::string* out_id) {
    ErrorCode thread_ec = EnsureGameThread();
    if (thread_ec != ErrorCode::Ok) {
        SetError(thread_ec, ErrorCodeToString(thread_ec));
        return thread_ec;
    }
    auto parsed = LoadHubConfigFile(file_path);
    if (!parsed.ok()) {
        SetError(parsed.error, parsed.message);
        return parsed.error;
    }
    if (out_id) *out_id = parsed.value.id;
    return RegisterHub(parsed.value);
}

ErrorCode HubManager::UnregisterHub(const std::string& id) {
    ErrorCode thread_ec = EnsureGameThread();
    if (thread_ec != ErrorCode::Ok) {
        SetError(thread_ec, ErrorCodeToString(thread_ec));
        return thread_ec;
    }
    Hub* hub = registry_.Get(id);
    if (!hub) {
        SetError(ErrorCode::NotFound, "Hub not found: " + id);
        return ErrorCode::NotFound;
    }

    const std::string scene_id = hub->GetSceneId();
    const bool emit_events = hub->GetConfig().features.event_support;
    const HubState prev_state = hub->GetState();

    if (current_hub_id_ == id) {
        current_hub_id_.clear();
        was_in_hub_ = false;
    }
    scenes_.MarkSceneUnloadedFromRuntime(id, frame_counter_);
    objects_.UnregisterAllForHub(id, frame_counter_);

    ErrorCode ec = registry_.Unregister(id);
    if (ec == ErrorCode::Ok && emit_events) {
        HubEventData ev;
        ev.type = HubEventType::OnHubUnregistered;
        ev.hub_id = id;
        ev.scene_id = scene_id;
        ev.previous_state = prev_state;
        ev.current_state = HubState::Unregistered;
        ev.timestamp_frame = frame_counter_;
        events_.Dispatch(ev);
    }
    return ec;
}

Result<HubConfig> HubManager::GetHubConfig(const std::string& id) const {
    const Hub* hub = registry_.Get(id);
    if (!hub) {
        return Result<HubConfig>::Failure(ErrorCode::NotFound, "Hub not found: " + id);
    }
    return Result<HubConfig>::Success(hub->GetConfig());
}

bool HubManager::IsInGatheringHub() {
    if (EnsureGameThread() != ErrorCode::Ok) return false;
    RefreshSnapshot();
    return snapshot_.valid && snapshot_.is_gathering_hub;
}

bool HubManager::IsCurrentHubLoaded() {
    if (EnsureGameThread() != ErrorCode::Ok) return false;
    Hub* cur = GetCurrentHub();
    return cur != nullptr && cur->IsLoaded();
}

bool HubManager::IsCurrentSceneLoaded() {
    if (EnsureGameThread() != ErrorCode::Ok) return false;
    RefreshSnapshot();
    return snapshot_.valid && snapshot_.scene_stack_depth > 0 && snapshot_.top_scene_addr != 0 &&
           snapshot_.top_scene_state == 1;
}

bool HubManager::IsPlayerInHub() {
    return IsInGatheringHub();
}

HubState HubManager::GetCurrentHubState() {
    if (EnsureGameThread() != ErrorCode::Ok) return HubState::Unregistered;
    Hub* cur = GetCurrentHub();
    return cur ? cur->GetState() : HubState::Unregistered;
}

std::string HubManager::GetCurrentSceneId() {
    if (EnsureGameThread() != ErrorCode::Ok) return {};
    if (Hub* cur = GetCurrentHub()) {
        return cur->GetSceneId();
    }
    if (snapshot_.valid && snapshot_.is_gathering_hub) {
        return snapshot_.location_id == 7 ? "native_v07_pub" : "native_v00_hub";
    }
    return {};
}

bool HubManager::IsInteractionAllowed() {
    if (EnsureGameThread() != ErrorCode::Ok) return false;
    RefreshSnapshot();
    return snapshot_.valid && snapshot_.is_gathering_hub && snapshot_.allow_interaction;
}

NativeRuntimeSnapshot HubManager::GetRuntimeSnapshot() {
    if (EnsureGameThread() != ErrorCode::Ok) return NativeRuntimeSnapshot{};
    RefreshSnapshot();
    return snapshot_;
}

} // namespace CustomGatheringHub
