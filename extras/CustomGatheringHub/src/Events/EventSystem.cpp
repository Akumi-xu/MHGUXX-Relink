#include "CustomGatheringHub/EventSystem.hpp"

#include <algorithm>

namespace CustomGatheringHub {

const char* HubEventTypeToString(HubEventType type) noexcept {
    switch (type) {
        case HubEventType::OnHubRegistered: return "OnHubRegistered";
        case HubEventType::OnHubUnregistered: return "OnHubUnregistered";
        case HubEventType::OnHubEnter: return "OnHubEnter";
        case HubEventType::OnHubExit: return "OnHubExit";
        case HubEventType::OnHubLoadStart: return "OnHubLoadStart";
        case HubEventType::OnHubLoadComplete: return "OnHubLoadComplete";
        case HubEventType::OnHubUnload: return "OnHubUnload";
        case HubEventType::OnHubStateChanged: return "OnHubStateChanged";
        case HubEventType::OnObjectRegistered: return "OnObjectRegistered";
        case HubEventType::OnObjectRemoved: return "OnObjectRemoved";
    }
    return "UnknownEvent";
}

void HubEvents::SetGameThreadId(std::thread::id id) noexcept {
    game_thread_id_ = id;
    has_thread_id_ = true;
}

void HubEvents::ClearGameThreadId() noexcept {
    has_thread_id_ = false;
    game_thread_id_ = std::thread::id{};
}

bool HubEvents::IsGameThread() const noexcept {
    return !has_thread_id_ || std::this_thread::get_id() == game_thread_id_;
}

Result<SubscriptionId> HubEvents::Subscribe(HubEventType type,
                                            EventCallback callback,
                                            const std::string& subscriber_tag,
                                            std::weak_ptr<void> lifetime_guard) {
    if (!IsGameThread()) {
        return Result<SubscriptionId>::Failure(ErrorCode::WrongThread,
                                               "Event subscription must run on the game thread");
    }
    if (!callback) {
        return Result<SubscriptionId>::Failure(ErrorCode::InvalidArgument,
                                               "Event callback must not be empty");
    }

    if (!subscriber_tag.empty()) {
        for (const auto& s : subscriptions_) {
            if (!s.removed && s.type == type && s.tag == subscriber_tag) {
                return Result<SubscriptionId>::Failure(ErrorCode::AlreadyExists,
                                                       "Duplicate subscriber tag for event");
            }
        }
        for (const auto& s : pending_add_) {
            if (!s.removed && s.type == type && s.tag == subscriber_tag) {
                return Result<SubscriptionId>::Failure(ErrorCode::AlreadyExists,
                                                       "Duplicate subscriber tag for event");
            }
        }
    }

    Subscription sub;
    sub.id = next_id_++;
    sub.type = type;
    sub.tag = subscriber_tag;
    sub.callback = std::move(callback);
    // Detect whether a guard was provided (owner_before works on non-empty weak_ptr).
    std::weak_ptr<void> empty_weak;
    sub.has_guard = lifetime_guard.owner_before(empty_weak) || empty_weak.owner_before(lifetime_guard);
    sub.guard = std::move(lifetime_guard);
    sub.removed = false;

    const SubscriptionId assigned_id = sub.id;
    if (dispatch_depth_ > 0) {
        pending_add_.push_back(std::move(sub));
    } else {
        subscriptions_.push_back(std::move(sub));
    }
    return Result<SubscriptionId>::Success(assigned_id);
}

ErrorCode HubEvents::Unsubscribe(SubscriptionId id) {
    if (!IsGameThread()) {
        return ErrorCode::WrongThread;
    }
    if (id == 0) {
        return ErrorCode::InvalidArgument;
    }
    for (auto& s : subscriptions_) {
        if (s.id == id && !s.removed) {
            s.removed = true;
            if (dispatch_depth_ == 0) {
                SweepRemoved();
            }
            return ErrorCode::Ok;
        }
    }
    for (auto& s : pending_add_) {
        if (s.id == id && !s.removed) {
            s.removed = true;
            return ErrorCode::Ok;
        }
    }
    return ErrorCode::NotFound;
}

size_t HubEvents::UnsubscribeByTag(const std::string& subscriber_tag) {
    if (!IsGameThread() || subscriber_tag.empty()) {
        return 0;
    }
    size_t count = 0;
    for (auto& s : subscriptions_) {
        if (!s.removed && s.tag == subscriber_tag) {
            s.removed = true;
            ++count;
        }
    }
    for (auto& s : pending_add_) {
        if (!s.removed && s.tag == subscriber_tag) {
            s.removed = true;
            ++count;
        }
    }
    if (dispatch_depth_ == 0 && count > 0) {
        SweepRemoved();
    }
    return count;
}

ErrorCode HubEvents::Dispatch(const HubEventData& data) {
    if (!IsGameThread()) {
        return ErrorCode::WrongThread;
    }

    ++dispatch_depth_;
    const size_t initial_count = subscriptions_.size();
    for (size_t i = 0; i < initial_count; ++i) {
        Subscription& sub = subscriptions_[i];
        if (sub.removed || sub.type != data.type) {
            continue;
        }
        if (sub.has_guard) {
            auto pinned = sub.guard.lock();
            if (!pinned) {
                sub.removed = true;
                continue;
            }
            sub.callback(data);
        } else {
            sub.callback(data);
        }
    }
    --dispatch_depth_;

    if (dispatch_depth_ == 0) {
        SweepRemoved();
        if (!pending_add_.empty()) {
            for (auto& p : pending_add_) {
                if (!p.removed) {
                    subscriptions_.push_back(std::move(p));
                }
            }
            pending_add_.clear();
        }
    }
    return ErrorCode::Ok;
}

size_t HubEvents::SubscriberCount() const noexcept {
    size_t count = 0;
    for (const auto& s : subscriptions_) {
        if (!s.removed && (!s.has_guard || !s.guard.expired())) {
            ++count;
        }
    }
    for (const auto& s : pending_add_) {
        if (!s.removed && (!s.has_guard || !s.guard.expired())) {
            ++count;
        }
    }
    return count;
}

size_t HubEvents::SubscriberCount(HubEventType type) const noexcept {
    size_t count = 0;
    for (const auto& s : subscriptions_) {
        if (!s.removed && s.type == type && (!s.has_guard || !s.guard.expired())) {
            ++count;
        }
    }
    for (const auto& s : pending_add_) {
        if (!s.removed && s.type == type && (!s.has_guard || !s.guard.expired())) {
            ++count;
        }
    }
    return count;
}

void HubEvents::Clear() {
    if (dispatch_depth_ > 0) {
        for (auto& s : subscriptions_) s.removed = true;
        for (auto& s : pending_add_) s.removed = true;
        return;
    }
    subscriptions_.clear();
    pending_add_.clear();
}

void HubEvents::SweepRemoved() {
    subscriptions_.erase(
        std::remove_if(subscriptions_.begin(), subscriptions_.end(),
                       [](const Subscription& s) {
                           return s.removed || (s.has_guard && s.guard.expired());
                       }),
        subscriptions_.end());
}

} // namespace CustomGatheringHub
