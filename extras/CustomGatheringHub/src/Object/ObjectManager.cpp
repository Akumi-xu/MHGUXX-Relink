#include "CustomGatheringHub/ObjectManager.hpp"

#include "CustomGatheringHub/EventSystem.hpp"
#include "CustomGatheringHub/HubRegistry.hpp"

namespace CustomGatheringHub {

ObjectManager::ObjectManager(HubRegistry& registry, HubEvents& events)
    : registry_(registry), events_(events) {}

ErrorCode ObjectManager::RegisterObject(const ObjectDescriptor& descriptor, uint64_t frame) {
    if (descriptor.id.empty() || descriptor.hub_id.empty()) {
        return ErrorCode::InvalidArgument;
    }
    Hub* hub = registry_.Get(descriptor.hub_id);
    if (!hub) {
        return ErrorCode::NotFound;
    }
    if (!hub->GetConfig().features.object_support && descriptor.type != ObjectType::Npc) {
        return ErrorCode::UnsupportedOperation;
    }
    if (!hub->GetConfig().features.npc_support && descriptor.type == ObjectType::Npc) {
        return ErrorCode::UnsupportedOperation;
    }
    if (objects_.find(descriptor.id) != objects_.end()) {
        return ErrorCode::AlreadyExists;
    }

    Entry entry;
    entry.desc = descriptor;
    if (entry.desc.scene_id.empty()) {
        entry.desc.scene_id = hub->GetSceneId();
    }
    entry.state = hub->IsLoaded() ? ObjectState::Active : ObjectState::Registered;
    objects_.emplace(entry.desc.id, std::move(entry));

    HubEventData ev;
    ev.type = HubEventType::OnObjectRegistered;
    ev.hub_id = descriptor.hub_id;
    ev.scene_id = objects_[descriptor.id].desc.scene_id;
    ev.object_id = descriptor.id;
    ev.current_state = hub->GetState();
    ev.timestamp_frame = frame;
    events_.Dispatch(ev);
    return ErrorCode::Ok;
}

ErrorCode ObjectManager::UnregisterObject(const std::string& object_id, uint64_t frame) {
    if (object_id.empty()) {
        return ErrorCode::InvalidArgument;
    }
    auto it = objects_.find(object_id);
    if (it == objects_.end()) {
        return ErrorCode::NotFound;
    }
    const std::string hub_id = it->second.desc.hub_id;
    const std::string scene_id = it->second.desc.scene_id;
    it->second.state = ObjectState::Destroyed;
    objects_.erase(it);

    HubEventData ev;
    ev.type = HubEventType::OnObjectRemoved;
    ev.hub_id = hub_id;
    ev.scene_id = scene_id;
    ev.object_id = object_id;
    ev.timestamp_frame = frame;
    events_.Dispatch(ev);
    return ErrorCode::Ok;
}

Result<ObjectDescriptor> ObjectManager::GetObject(const std::string& object_id) const {
    auto it = objects_.find(object_id);
    if (it == objects_.end()) {
        return Result<ObjectDescriptor>::Failure(ErrorCode::NotFound, "Object not found: " + object_id);
    }
    return Result<ObjectDescriptor>::Success(it->second.desc);
}

Result<ObjectState> ObjectManager::GetObjectState(const std::string& object_id) const {
    auto it = objects_.find(object_id);
    if (it == objects_.end()) {
        return Result<ObjectState>::Failure(ErrorCode::NotFound, "Object not found: " + object_id);
    }
    return Result<ObjectState>::Success(it->second.state);
}

std::vector<ObjectDescriptor> ObjectManager::GetObjectsForHub(const std::string& hub_id) const {
    std::vector<ObjectDescriptor> out;
    for (const auto& [_, entry] : objects_) {
        if (entry.desc.hub_id == hub_id) {
            out.push_back(entry.desc);
        }
    }
    return out;
}

std::vector<ObjectDescriptor> ObjectManager::GetObjectsForScene(const std::string& scene_id) const {
    std::vector<ObjectDescriptor> out;
    for (const auto& [_, entry] : objects_) {
        if (entry.desc.scene_id == scene_id) {
            out.push_back(entry.desc);
        }
    }
    return out;
}

std::vector<ObjectDescriptor> ObjectManager::GetObjectsByType(ObjectType type) const {
    std::vector<ObjectDescriptor> out;
    for (const auto& [_, entry] : objects_) {
        if (entry.desc.type == type) {
            out.push_back(entry.desc);
        }
    }
    return out;
}

void ObjectManager::OnSceneLoaded(const std::string& hub_id) {
    for (auto& [_, entry] : objects_) {
        if (entry.desc.hub_id == hub_id) {
            entry.state = ObjectState::Active;
        }
    }
}

void ObjectManager::OnSceneUnloaded(const std::string& hub_id) {
    for (auto& [_, entry] : objects_) {
        if (entry.desc.hub_id == hub_id) {
            entry.state = ObjectState::Inactive;
        }
    }
}

size_t ObjectManager::UnregisterAllForHub(const std::string& hub_id, uint64_t frame) {
    std::vector<std::string> ids;
    for (const auto& [id, entry] : objects_) {
        if (entry.desc.hub_id == hub_id) {
            ids.push_back(id);
        }
    }
    for (const auto& id : ids) {
        UnregisterObject(id, frame);
    }
    return ids.size();
}

bool ObjectManager::SupportsNativeDynamicSpawn(ObjectType /*type*/) noexcept {
    // MHGU 1.4.0 has no verified runtime dynamic NPC/prop/facility spawner.
    return false;
}

ErrorCode ObjectManager::RequestNativeDynamicSpawn(const std::string& object_id) const {
    if (objects_.find(object_id) == objects_.end()) {
        return ErrorCode::NotFound;
    }
    return ErrorCode::UnsupportedOperation;
}

void ObjectManager::Clear() {
    objects_.clear();
}

} // namespace CustomGatheringHub
