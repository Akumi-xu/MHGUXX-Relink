#include "CustomGatheringHub/HubRegistry.hpp"

#include "CustomGatheringHub/ConfigLoader.hpp"

namespace CustomGatheringHub {

Result<Hub*> HubRegistry::Register(const HubConfig& config) {
    std::string err;
    ErrorCode ec = ValidateHubConfig(config, &err);
    if (ec != ErrorCode::Ok) {
        return Result<Hub*>::Failure(ec, err);
    }
    if (hubs_.find(config.id) != hubs_.end()) {
        return Result<Hub*>::Failure(ErrorCode::AlreadyExists,
                                     "Hub already registered: " + config.id);
    }
    auto hub = std::make_unique<Hub>(config);
    Hub* raw = hub.get();
    hubs_.emplace(config.id, std::move(hub));
    return Result<Hub*>::Success(raw);
}

ErrorCode HubRegistry::Unregister(const std::string& id) {
    if (id.empty()) {
        return ErrorCode::InvalidArgument;
    }
    auto it = hubs_.find(id);
    if (it == hubs_.end()) {
        return ErrorCode::NotFound;
    }
    hubs_.erase(it);
    return ErrorCode::Ok;
}

Hub* HubRegistry::Get(const std::string& id) noexcept {
    auto it = hubs_.find(id);
    return it == hubs_.end() ? nullptr : it->second.get();
}

const Hub* HubRegistry::Get(const std::string& id) const noexcept {
    auto it = hubs_.find(id);
    return it == hubs_.end() ? nullptr : it->second.get();
}

bool HubRegistry::Exists(const std::string& id) const noexcept {
    return hubs_.find(id) != hubs_.end();
}

std::vector<std::string> HubRegistry::ListIds() const {
    std::vector<std::string> ids;
    ids.reserve(hubs_.size());
    for (const auto& [id, _] : hubs_) {
        ids.push_back(id);
    }
    return ids;
}

std::vector<Hub*> HubRegistry::ListAll() const {
    std::vector<Hub*> out;
    out.reserve(hubs_.size());
    for (const auto& [_, hub] : hubs_) {
        out.push_back(hub.get());
    }
    return out;
}

Hub* HubRegistry::FindBySceneId(const std::string& scene_id) noexcept {
    if (scene_id.empty()) return nullptr;
    for (const auto& [_, hub] : hubs_) {
        if (hub->GetSceneId() == scene_id) {
            return hub.get();
        }
    }
    return nullptr;
}

Hub* HubRegistry::FindByCarrierLocation(uint8_t location_id, uint8_t sub_area) noexcept {
    Hub* fallback = nullptr;
    for (const auto& [_, hub] : hubs_) {
        if (!hub->IsEnabled()) continue;
        const auto& sc = hub->GetConfig().scene;
        if (sc.carrier_location_id == location_id) {
            if (sc.sub_area == sub_area) {
                return hub.get();
            }
            if (!fallback) {
                fallback = hub.get();
            }
        }
    }
    return fallback;
}

void HubRegistry::Clear() {
    hubs_.clear();
}

} // namespace CustomGatheringHub
