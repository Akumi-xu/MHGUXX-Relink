#include "CustomGatheringHub/Hub.hpp"

namespace CustomGatheringHub {

Hub::Hub(HubConfig config) : config_(std::move(config)), state_(HubState::Registered) {}

bool Hub::IsLoaded() const noexcept {
    return state_ == HubState::Loaded || state_ == HubState::Active;
}

} // namespace CustomGatheringHub
