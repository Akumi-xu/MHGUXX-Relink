#pragma once

#include "CustomGatheringHub/Types.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace CustomGatheringHub {

class HubRegistry;
class HubEvents;

class ObjectManager {
public:
    ObjectManager(HubRegistry& registry, HubEvents& events);

    ErrorCode RegisterObject(const ObjectDescriptor& descriptor, uint64_t frame = 0);
    ErrorCode UnregisterObject(const std::string& object_id, uint64_t frame = 0);

    Result<ObjectDescriptor> GetObject(const std::string& object_id) const;
    Result<ObjectState> GetObjectState(const std::string& object_id) const;

    std::vector<ObjectDescriptor> GetObjectsForHub(const std::string& hub_id) const;
    std::vector<ObjectDescriptor> GetObjectsForScene(const std::string& scene_id) const;
    std::vector<ObjectDescriptor> GetObjectsByType(ObjectType type) const;

    // Lifecycle transitions invoked by SceneManager / HubManager.
    void OnSceneLoaded(const std::string& hub_id);
    void OnSceneUnloaded(const std::string& hub_id);
    size_t UnregisterAllForHub(const std::string& hub_id, uint64_t frame = 0);

    // Honest native capability reporting for MHGU 1.4.0:
    // MHGU stores NPCs/props/facilities statically in npc.arc / a00.arc and exposes
    // no verified runtime dynamic spawner API.
    static bool SupportsNativeDynamicSpawn(ObjectType type) noexcept;
    ErrorCode RequestNativeDynamicSpawn(const std::string& object_id) const;

    size_t Count() const noexcept { return objects_.size(); }
    void Clear();

private:
    struct Entry {
        ObjectDescriptor desc;
        ObjectState state = ObjectState::Registered;
    };

    HubRegistry& registry_;
    HubEvents& events_;
    std::unordered_map<std::string, Entry> objects_;
};

} // namespace CustomGatheringHub
