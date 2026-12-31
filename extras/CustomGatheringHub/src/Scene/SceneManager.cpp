#include "CustomGatheringHub/SceneManager.hpp"

#include "CustomGatheringHub/EventSystem.hpp"
#include "CustomGatheringHub/HubRegistry.hpp"
#include "CustomGatheringHub/Integration.hpp"
#include "CustomGatheringHub/ObjectManager.hpp"

namespace CustomGatheringHub {

SceneManager::SceneManager(HubRegistry& registry, ObjectManager& objects, HubEvents& events)
    : registry_(registry), objects_(objects), events_(events) {}

void SceneManager::SetHubStateWithEvent(Hub& hub, HubState new_state, ErrorCode err, uint64_t frame) {
    const HubState prev = hub.GetState();
    if (prev == new_state && err == ErrorCode::Ok) {
        return;
    }
    hub.SetState(new_state);
    if (hub.GetConfig().features.event_support) {
        HubEventData ev;
        ev.type = HubEventType::OnHubStateChanged;
        ev.hub_id = hub.GetId();
        ev.scene_id = hub.GetSceneId();
        ev.previous_state = prev;
        ev.current_state = new_state;
        ev.error = err;
        ev.timestamp_frame = frame;
        events_.Dispatch(ev);
    }
}

ErrorCode SceneManager::LoadScene(const std::string& hub_id,
                                  const NativeRuntimeSnapshot& snapshot,
                                  uint64_t frame) {
    if (phase_ == LifecyclePhase::Uninitialized || phase_ == LifecyclePhase::ShuttingDown) {
        return ErrorCode::UnsafeLifecyclePhase;
    }
    Hub* hub = registry_.Get(hub_id);
    if (!hub) {
        return ErrorCode::NotFound;
    }
    if (!hub->IsEnabled()) {
        load_states_[hub_id] = SceneLoadState::Failed;
        SetHubStateWithEvent(*hub, HubState::Error, ErrorCode::InvalidState, frame);
        return ErrorCode::InvalidState;
    }
    if (GetLoadState(hub_id) == SceneLoadState::Loaded || GetLoadState(hub_id) == SceneLoadState::Loading) {
        return ErrorCode::AlreadyExists;
    }
    if (snapshot.online) {
        return ErrorCode::OnlineRestricted;
    }
    if (snapshot.quest_active) {
        return ErrorCode::QuestActive;
    }
    if (snapshot.move_command != 0) {
        return ErrorCode::SceneBusy;
    }

    load_states_[hub_id] = SceneLoadState::Loading;
    SetHubStateWithEvent(*hub, HubState::Loading, ErrorCode::Ok, frame);

    if (hub->GetConfig().features.event_support) {
        HubEventData ev;
        ev.type = HubEventType::OnHubLoadStart;
        ev.hub_id = hub->GetId();
        ev.scene_id = hub->GetSceneId();
        ev.previous_state = HubState::Registered;
        ev.current_state = HubState::Loading;
        ev.timestamp_frame = frame;
        events_.Dispatch(ev);
    }

    // If a live bridge is attached and the player is not already in the target
    // carrier location, ask the bridge to perform a native transition.
    if (bridge_ && bridge_->IsAttached()) {
        const auto& sc = hub->GetConfig().scene;
        const bool already_there = snapshot.valid &&
                                   snapshot.is_gathering_hub &&
                                   snapshot.location_id == sc.carrier_location_id &&
                                   snapshot.area_id == sc.sub_area;
        if (!already_there) {
            ErrorCode tr = bridge_->RequestSceneTransition(sc.carrier_location_id, sc.sub_area);
            if (tr != ErrorCode::Ok) {
                load_states_[hub_id] = SceneLoadState::Failed;
                SetHubStateWithEvent(*hub, HubState::Error, tr, frame);
                return tr;
            }
        }
    }

    load_states_[hub_id] = SceneLoadState::Loaded;
    active_hub_id_ = hub->GetId();
    active_scene_id_ = hub->GetSceneId();
    hub->SetLoadedGeneration(snapshot.generation);
    SetHubStateWithEvent(*hub, HubState::Loaded, ErrorCode::Ok, frame);
    objects_.OnSceneLoaded(hub->GetId());

    if (hub->GetConfig().features.event_support) {
        HubEventData ev;
        ev.type = HubEventType::OnHubLoadComplete;
        ev.hub_id = hub->GetId();
        ev.scene_id = hub->GetSceneId();
        ev.previous_state = HubState::Loading;
        ev.current_state = HubState::Loaded;
        ev.timestamp_frame = frame;
        events_.Dispatch(ev);
    }
    return ErrorCode::Ok;
}

ErrorCode SceneManager::UnloadScene(const std::string& hub_id, uint64_t frame) {
    if (phase_ == LifecyclePhase::Uninitialized) {
        return ErrorCode::UnsafeLifecyclePhase;
    }
    Hub* hub = registry_.Get(hub_id);
    if (!hub) {
        return ErrorCode::NotFound;
    }
    SceneLoadState st = GetLoadState(hub_id);
    if (st == SceneLoadState::Unloaded || st == SceneLoadState::Unloading) {
        return ErrorCode::InvalidState;
    }

    const HubState prev = hub->GetState();
    load_states_[hub_id] = SceneLoadState::Unloading;
    SetHubStateWithEvent(*hub, HubState::Unloading, ErrorCode::Ok, frame);

    objects_.OnSceneUnloaded(hub_id);
    if (active_hub_id_ == hub_id) {
        active_hub_id_.clear();
        active_scene_id_.clear();
    }

    load_states_[hub_id] = SceneLoadState::Unloaded;
    SetHubStateWithEvent(*hub, HubState::Registered, ErrorCode::Ok, frame);

    if (hub->GetConfig().features.event_support) {
        HubEventData ev;
        ev.type = HubEventType::OnHubUnload;
        ev.hub_id = hub->GetId();
        ev.scene_id = hub->GetSceneId();
        ev.previous_state = prev;
        ev.current_state = HubState::Registered;
        ev.timestamp_frame = frame;
        events_.Dispatch(ev);
    }
    return ErrorCode::Ok;
}

ErrorCode SceneManager::SwitchScene(const std::string& target_hub_id,
                                    const NativeRuntimeSnapshot& snapshot,
                                    uint64_t frame) {
    if (phase_ == LifecyclePhase::Uninitialized || phase_ == LifecyclePhase::ShuttingDown) {
        return ErrorCode::UnsafeLifecyclePhase;
    }
    Hub* target = registry_.Get(target_hub_id);
    if (!target) {
        return ErrorCode::NotFound;
    }
    if (!target->IsEnabled()) {
        return ErrorCode::InvalidState;
    }
    if (snapshot.online) {
        return ErrorCode::OnlineRestricted;
    }
    if (snapshot.quest_active) {
        return ErrorCode::QuestActive;
    }
    if (snapshot.move_command != 0) {
        return ErrorCode::SceneBusy;
    }
    if (active_hub_id_ == target_hub_id) {
        return ErrorCode::Ok;
    }

    const std::string previous_id = active_hub_id_;
    if (!previous_id.empty()) {
        UnloadScene(previous_id, frame);
    }
    return LoadScene(target_hub_id, snapshot, frame);
}

SceneLoadState SceneManager::GetLoadState(const std::string& hub_id) const noexcept {
    auto it = load_states_.find(hub_id);
    return it == load_states_.end() ? SceneLoadState::Unloaded : it->second;
}

Result<SceneConfig> SceneManager::GetSceneConfig(const std::string& hub_id) const {
    const Hub* hub = registry_.Get(hub_id);
    if (!hub) {
        return Result<SceneConfig>::Failure(ErrorCode::NotFound, "Hub not found: " + hub_id);
    }
    return Result<SceneConfig>::Success(hub->GetConfig().scene);
}

std::vector<ObjectDescriptor> SceneManager::GetSceneObjects(const std::string& scene_id) const {
    return objects_.GetObjectsForScene(scene_id);
}

void SceneManager::MarkSceneLoadedFromRuntime(const std::string& hub_id, uint32_t generation, uint64_t frame) {
    Hub* hub = registry_.Get(hub_id);
    if (!hub) return;

    const SceneLoadState prev_load = GetLoadState(hub_id);
    if (prev_load != SceneLoadState::Loaded) {
        if (hub->GetConfig().features.event_support) {
            HubEventData start_ev;
            start_ev.type = HubEventType::OnHubLoadStart;
            start_ev.hub_id = hub->GetId();
            start_ev.scene_id = hub->GetSceneId();
            start_ev.previous_state = hub->GetState();
            start_ev.current_state = HubState::Loading;
            start_ev.timestamp_frame = frame;
            events_.Dispatch(start_ev);
        }
        load_states_[hub_id] = SceneLoadState::Loaded;
        active_hub_id_ = hub->GetId();
        active_scene_id_ = hub->GetSceneId();
        hub->SetLoadedGeneration(generation);
        objects_.OnSceneLoaded(hub->GetId());
        if (hub->GetConfig().features.event_support) {
            HubEventData done_ev;
            done_ev.type = HubEventType::OnHubLoadComplete;
            done_ev.hub_id = hub->GetId();
            done_ev.scene_id = hub->GetSceneId();
            done_ev.previous_state = HubState::Loading;
            done_ev.current_state = HubState::Loaded;
            done_ev.timestamp_frame = frame;
            events_.Dispatch(done_ev);
        }
    }
    SetHubStateWithEvent(*hub, HubState::Active, ErrorCode::Ok, frame);
}

void SceneManager::MarkSceneUnloadedFromRuntime(const std::string& hub_id, uint64_t frame) {
    if (GetLoadState(hub_id) != SceneLoadState::Unloaded) {
        UnloadScene(hub_id, frame);
    }
}

void SceneManager::Clear() {
    load_states_.clear();
    active_hub_id_.clear();
    active_scene_id_.clear();
}

} // namespace CustomGatheringHub
