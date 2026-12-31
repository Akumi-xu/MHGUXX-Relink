#pragma once

#include "CustomGatheringHub/Hub.hpp"
#include "CustomGatheringHub/Types.hpp"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace CustomGatheringHub {

class HubRegistry {
public:
    HubRegistry() = default;

    Result<Hub*> Register(const HubConfig& config);
    ErrorCode Unregister(const std::string& id);

    Hub* Get(const std::string& id) noexcept;
    const Hub* Get(const std::string& id) const noexcept;
    bool Exists(const std::string& id) const noexcept;

    std::vector<std::string> ListIds() const;
    std::vector<Hub*> ListAll() const;

    Hub* FindBySceneId(const std::string& scene_id) noexcept;
    Hub* FindByCarrierLocation(uint8_t location_id, uint8_t sub_area) noexcept;

    size_t Count() const noexcept { return hubs_.size(); }
    void Clear();

private:
    std::unordered_map<std::string, std::unique_ptr<Hub>> hubs_;
};

} // namespace CustomGatheringHub
