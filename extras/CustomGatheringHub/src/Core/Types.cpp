#include "CustomGatheringHub/Types.hpp"

namespace CustomGatheringHub {

const char* ErrorCodeToString(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::Ok: return "Ok";
        case ErrorCode::NotInitialized: return "NotInitialized";
        case ErrorCode::AlreadyInitialized: return "AlreadyInitialized";
        case ErrorCode::InvalidArgument: return "InvalidArgument";
        case ErrorCode::NotFound: return "NotFound";
        case ErrorCode::AlreadyExists: return "AlreadyExists";
        case ErrorCode::InvalidState: return "InvalidState";
        case ErrorCode::UnsafeLifecyclePhase: return "UnsafeLifecyclePhase";
        case ErrorCode::WrongThread: return "WrongThread";
        case ErrorCode::NotInGatheringHub: return "NotInGatheringHub";
        case ErrorCode::SceneBusy: return "SceneBusy";
        case ErrorCode::SceneLoadFailed: return "SceneLoadFailed";
        case ErrorCode::ConfigParseError: return "ConfigParseError";
        case ErrorCode::ConfigValidationError: return "ConfigValidationError";
        case ErrorCode::UnsupportedOperation: return "UnsupportedOperation";
        case ErrorCode::HostUnavailable: return "HostUnavailable";
        case ErrorCode::OnlineRestricted: return "OnlineRestricted";
        case ErrorCode::QuestActive: return "QuestActive";
    }
    return "UnknownError";
}

const char* HubStateToString(HubState state) noexcept {
    switch (state) {
        case HubState::Unregistered: return "Unregistered";
        case HubState::Registered: return "Registered";
        case HubState::Loading: return "Loading";
        case HubState::Loaded: return "Loaded";
        case HubState::Active: return "Active";
        case HubState::Unloading: return "Unloading";
        case HubState::Error: return "Error";
    }
    return "Unknown";
}

const char* SceneLoadStateToString(SceneLoadState state) noexcept {
    switch (state) {
        case SceneLoadState::Unloaded: return "Unloaded";
        case SceneLoadState::Loading: return "Loading";
        case SceneLoadState::Loaded: return "Loaded";
        case SceneLoadState::Unloading: return "Unloading";
        case SceneLoadState::Failed: return "Failed";
    }
    return "Unknown";
}

const char* LifecyclePhaseToString(LifecyclePhase phase) noexcept {
    switch (phase) {
        case LifecyclePhase::Uninitialized: return "Uninitialized";
        case LifecyclePhase::Initializing: return "Initializing";
        case LifecyclePhase::Running: return "Running";
        case LifecyclePhase::SceneTransition: return "SceneTransition";
        case LifecyclePhase::ShuttingDown: return "ShuttingDown";
    }
    return "Unknown";
}

const char* ObjectTypeToString(ObjectType type) noexcept {
    switch (type) {
        case ObjectType::Npc: return "Npc";
        case ObjectType::Interactive: return "Interactive";
        case ObjectType::Decoration: return "Decoration";
        case ObjectType::Facility: return "Facility";
        case ObjectType::CustomEntity: return "CustomEntity";
    }
    return "Unknown";
}

const char* ObjectStateToString(ObjectState state) noexcept {
    switch (state) {
        case ObjectState::Registered: return "Registered";
        case ObjectState::Active: return "Active";
        case ObjectState::Inactive: return "Inactive";
        case ObjectState::Destroyed: return "Destroyed";
    }
    return "Unknown";
}

} // namespace CustomGatheringHub
