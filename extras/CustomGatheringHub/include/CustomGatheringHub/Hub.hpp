#pragma once

#include "CustomGatheringHub/Types.hpp"

#include <cstdint>
#include <string>

namespace CustomGatheringHub {

class Hub {
public:
    explicit Hub(HubConfig config);

    const std::string& GetId() const noexcept { return config_.id; }
    const std::string& GetName() const noexcept { return config_.name; }
    HubState GetState() const noexcept { return state_; }
    const HubConfig& GetConfig() const noexcept { return config_; }
    bool IsEnabled() const noexcept { return config_.enabled; }
    bool IsLoaded() const noexcept;
    bool IsActive() const noexcept { return state_ == HubState::Active; }
    const std::string& GetSceneId() const noexcept { return config_.scene.scene_id; }
    uint32_t GetLoadedGeneration() const noexcept { return loaded_generation_; }

    // Internal lifecycle updates driven by HubManager / SceneManager.
    void SetState(HubState new_state) noexcept { state_ = new_state; }
    void SetLoadedGeneration(uint32_t gen) noexcept { loaded_generation_ = gen; }
    void UpdateConfig(const HubConfig& config) { config_ = config; }

private:
    HubConfig config_;
    HubState state_ = HubState::Registered;
    uint32_t loaded_generation_ = 0;
};

} // namespace CustomGatheringHub
