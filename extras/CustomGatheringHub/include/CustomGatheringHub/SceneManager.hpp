#pragma once

#include "CustomGatheringHub/Types.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace CustomGatheringHub {

class Hub;
class HubRegistry;
class ObjectManager;
class HubEvents;
class IRelinkBridge;

class SceneManager {
public:
    SceneManager(HubRegistry& registry, ObjectManager& objects, HubEvents& events);

    void SetBridge(IRelinkBridge* bridge) noexcept { bridge_ = bridge; }
    void SetLifecyclePhase(LifecyclePhase phase) noexcept { phase_ = phase; }

    ErrorCode LoadScene(const std::string& hub_id, const NativeRuntimeSnapshot& snapshot, uint64_t frame);
    ErrorCode UnloadScene(const std::string& hub_id, uint64_t frame);
    ErrorCode SwitchScene(const std::string& target_hub_id, const NativeRuntimeSnapshot& snapshot, uint64_t frame);

    SceneLoadState GetLoadState(const std::string& hub_id) const noexcept;
    const std::string& GetActiveHubId() const noexcept { return active_hub_id_; }
    const std::string& GetActiveSceneId() const noexcept { return active_scene_id_; }
    Result<SceneConfig> GetSceneConfig(const std::string& hub_id) const;
    std::vector<ObjectDescriptor> GetSceneObjects(const std::string& scene_id) const;

    void MarkSceneLoadedFromRuntime(const std::string& hub_id, uint32_t generation, uint64_t frame);
    void MarkSceneUnloadedFromRuntime(const std::string& hub_id, uint64_t frame);
    void Clear();

private:
    void SetHubStateWithEvent(Hub& hub, HubState new_state, ErrorCode err, uint64_t frame);

    HubRegistry& registry_;
    ObjectManager& objects_;
    HubEvents& events_;
    IRelinkBridge* bridge_ = nullptr;
    LifecyclePhase phase_ = LifecyclePhase::Uninitialized;

    std::unordered_map<std::string, SceneLoadState> load_states_;
    std::string active_hub_id_;
    std::string active_scene_id_;
};

} // namespace CustomGatheringHub
