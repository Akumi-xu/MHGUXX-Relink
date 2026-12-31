#pragma once

#include "CustomGatheringHub/Types.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace CustomGatheringHub {

enum class HubEventType : uint32_t {
    OnHubRegistered = 0,
    OnHubUnregistered = 1,
    OnHubEnter = 2,
    OnHubExit = 3,
    OnHubLoadStart = 4,
    OnHubLoadComplete = 5,
    OnHubUnload = 6,
    OnHubStateChanged = 7,
    OnObjectRegistered = 8,
    OnObjectRemoved = 9
};

const char* HubEventTypeToString(HubEventType type) noexcept;

struct HubEventData {
    HubEventType type = HubEventType::OnHubStateChanged;
    std::string hub_id;
    std::string scene_id;
    std::string object_id;
    HubState previous_state = HubState::Unregistered;
    HubState current_state = HubState::Unregistered;
    ErrorCode error = ErrorCode::Ok;
    uint64_t timestamp_frame = 0;
};

using SubscriptionId = uint64_t;
using EventCallback = std::function<void(const HubEventData&)>;

class HubEvents {
public:
    HubEvents() = default;
    ~HubEvents() = default;

    HubEvents(const HubEvents&) = delete;
    HubEvents& operator=(const HubEvents&) = delete;

    void SetGameThreadId(std::thread::id id) noexcept;
    void ClearGameThreadId() noexcept;

    // Subscribes to an event. If subscriber_tag is non-empty and already subscribed
    // for the same event type, returns ErrorCode::AlreadyExists.
    Result<SubscriptionId> Subscribe(HubEventType type,
                                     EventCallback callback,
                                     const std::string& subscriber_tag = {},
                                     std::weak_ptr<void> lifetime_guard = {});

    ErrorCode Unsubscribe(SubscriptionId id);
    size_t UnsubscribeByTag(const std::string& subscriber_tag);

    ErrorCode Dispatch(const HubEventData& data);

    size_t SubscriberCount() const noexcept;
    size_t SubscriberCount(HubEventType type) const noexcept;
    void Clear();

private:
    struct Subscription {
        SubscriptionId id = 0;
        HubEventType type = HubEventType::OnHubStateChanged;
        std::string tag;
        EventCallback callback;
        bool has_guard = false;
        std::weak_ptr<void> guard;
        bool removed = false;
    };

    bool IsGameThread() const noexcept;
    void SweepRemoved();

    bool has_thread_id_ = false;
    std::thread::id game_thread_id_{};
    SubscriptionId next_id_ = 1;
    uint32_t dispatch_depth_ = 0;
    std::vector<Subscription> subscriptions_;
    std::vector<Subscription> pending_add_;
};

} // namespace CustomGatheringHub
