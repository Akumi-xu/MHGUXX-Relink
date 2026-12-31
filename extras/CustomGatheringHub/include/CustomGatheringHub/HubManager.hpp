#pragma once

#include "CustomGatheringHub/ConfigLoader.hpp"
#include "CustomGatheringHub/EventSystem.hpp"
#include "CustomGatheringHub/Hub.hpp"
#include "CustomGatheringHub/HubRegistry.hpp"
#include "CustomGatheringHub/Integration.hpp"
#include "CustomGatheringHub/ObjectManager.hpp"
#include "CustomGatheringHub/SceneManager.hpp"
#include "CustomGatheringHub/Types.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

struct RmHostApi;

namespace CustomGatheringHub {

class HubManager {
public:
    static HubManager& Instance();

    HubManager(const HubManager&) = delete;
    HubManager& operator=(const HubManager&) = delete;

    // Lifecycle
    ErrorCode Initialize(const RmHostApi* api);
    ErrorCode InitializeWithBridge(std::shared_ptr<IRelinkBridge> bridge);
    void Shutdown();

    bool IsInitialized() const noexcept { return initialized_; }
    LifecyclePhase GetLifecyclePhase() const noexcept { return phase_; }
    const std::string& GetLastError() const noexcept { return last_error_; }
    void Tick(double dt = 0.0);

    // Hub management
    Hub* GetCurrentHub() noexcept;
    Hub* GetHub(const std::string& id) noexcept;
    std::vector<Hub*> GetAllHubs() const;
    bool HasHub(const std::string& id) const noexcept;

    ErrorCode RegisterHub(const HubConfig& config);
    ErrorCode RegisterHubFromJson(const std::string& json_text, std::string* out_id = nullptr);
    ErrorCode RegisterHubFromFile(const std::string& file_path, std::string* out_id = nullptr);
    ErrorCode UnregisterHub(const std::string& id);
    Result<HubConfig> GetHubConfig(const std::string& id) const;

    // Real-time status queries (always backed by live runtime snapshot)
    bool IsInGatheringHub();
    bool IsCurrentHubLoaded();
    bool IsCurrentSceneLoaded();
    bool IsPlayerInHub();
    HubState GetCurrentHubState();
    std::string GetCurrentSceneId();
    bool IsInteractionAllowed();
    NativeRuntimeSnapshot GetRuntimeSnapshot();

    // Subsystem accessors
    SceneManager& Scenes() noexcept { return scenes_; }
    ObjectManager& Objects() noexcept { return objects_; }
    HubEvents& Events() noexcept { return events_; }

private:
    HubManager();
    ~HubManager();

    ErrorCode EnsureGameThread() const noexcept;
    void RefreshSnapshot();
    void ApplyRuntimeStateChanges();
    void SetError(ErrorCode code, const std::string& msg);

    bool initialized_ = false;
    LifecyclePhase phase_ = LifecyclePhase::Uninitialized;
    std::thread::id game_thread_id_{};
    std::shared_ptr<IRelinkBridge> bridge_;

    HubEvents events_;
    HubRegistry registry_;
    ObjectManager objects_;
    SceneManager scenes_;

    NativeRuntimeSnapshot snapshot_{};
    bool was_in_hub_ = false;
    std::string current_hub_id_;
    uint32_t last_generation_ = 0;
    uint64_t frame_counter_ = 0;
    std::string last_error_;
};

} // namespace CustomGatheringHub
