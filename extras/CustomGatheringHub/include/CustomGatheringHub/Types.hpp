#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>

namespace CustomGatheringHub {

inline constexpr uint32_t kApiVersionMajor = 1;
inline constexpr uint32_t kApiVersionMinor = 0;
inline constexpr uint32_t kApiVersionPatch = 0;
inline constexpr uint32_t kCApiVersion = 1;

enum class ErrorCode : int32_t {
    Ok = 0,
    NotInitialized = 1,
    AlreadyInitialized = 2,
    InvalidArgument = 3,
    NotFound = 4,
    AlreadyExists = 5,
    InvalidState = 6,
    UnsafeLifecyclePhase = 7,
    WrongThread = 8,
    NotInGatheringHub = 9,
    SceneBusy = 10,
    SceneLoadFailed = 11,
    ConfigParseError = 12,
    ConfigValidationError = 13,
    UnsupportedOperation = 14,
    HostUnavailable = 15,
    OnlineRestricted = 16,
    QuestActive = 17
};

const char* ErrorCodeToString(ErrorCode code) noexcept;

template <typename T>
struct Result {
    ErrorCode error = ErrorCode::Ok;
    std::string message;
    T value{};

    bool ok() const noexcept { return error == ErrorCode::Ok; }
    explicit operator bool() const noexcept { return ok(); }

    static Result<T> Success(T v) {
        Result<T> r;
        r.error = ErrorCode::Ok;
        r.value = std::move(v);
        return r;
    }

    static Result<T> Failure(ErrorCode code, std::string msg = {}) {
        Result<T> r;
        r.error = code;
        r.message = msg.empty() ? ErrorCodeToString(code) : std::move(msg);
        return r;
    }
};

enum class HubState : uint32_t {
    Unregistered = 0,
    Registered = 1,
    Loading = 2,
    Loaded = 3,
    Active = 4,
    Unloading = 5,
    Error = 6
};

const char* HubStateToString(HubState state) noexcept;

enum class SceneLoadState : uint32_t {
    Unloaded = 0,
    Loading = 1,
    Loaded = 2,
    Unloading = 3,
    Failed = 4
};

const char* SceneLoadStateToString(SceneLoadState state) noexcept;

enum class LifecyclePhase : uint32_t {
    Uninitialized = 0,
    Initializing = 1,
    Running = 2,
    SceneTransition = 3,
    ShuttingDown = 4
};

const char* LifecyclePhaseToString(LifecyclePhase phase) noexcept;

enum class ObjectType : uint32_t {
    Npc = 0,
    Interactive = 1,
    Decoration = 2,
    Facility = 3,
    CustomEntity = 4
};

const char* ObjectTypeToString(ObjectType type) noexcept;

enum class ObjectState : uint32_t {
    Registered = 0,
    Active = 1,
    Inactive = 2,
    Destroyed = 3
};

const char* ObjectStateToString(ObjectState state) noexcept;

struct HubFeaturesConfig {
    bool npc_support = true;
    bool object_support = true;
    bool event_support = true;
};

struct SceneConfig {
    std::string scene_id;
    bool load_on_demand = true;
    uint8_t carrier_location_id = 0; // 0 = Hunters Hub, 7 = Hunters Pub
    uint8_t sub_area = 0;            // 0 = main hall/outdoor, 1 = prep/indoor
};

struct HubConfig {
    std::string id;
    std::string name;
    bool enabled = true;
    SceneConfig scene;
    HubFeaturesConfig features;
    std::unordered_map<std::string, std::string> metadata;
};

struct ObjectDescriptor {
    std::string id;
    std::string hub_id;
    std::string scene_id;
    std::string name;
    ObjectType type = ObjectType::CustomEntity;
    float position[3] = {0.0f, 0.0f, 0.0f};
    float rotation_y = 0.0f;
    bool interactive = false;
    std::unordered_map<std::string, std::string> metadata;
};

struct NativeRuntimeSnapshot {
    bool valid = false;
    uint32_t mode = 0;
    uint8_t location_id = 0xFF;
    uint8_t area_id = 0;
    uint8_t prev_location_id = 0xFF;
    uint8_t prev_area_id = 0;
    uint32_t scene_stack_depth = 0;
    uint32_t top_scene_addr = 0;
    uint32_t top_scene_state = 0;
    uint32_t move_command = 0;
    bool quest_active = false;
    bool online = false;
    bool is_gathering_hub = false;
    bool is_village = false;
    bool is_quest = false;
    bool allow_interaction = false;
    uint32_t generation = 0;
};

inline bool IsGatheringHubLocation(uint8_t location_id) noexcept {
    return location_id == 0 || location_id == 7;
}

} // namespace CustomGatheringHub
