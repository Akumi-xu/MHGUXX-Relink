#pragma once

#include "CustomGatheringHub/Types.hpp"

#include <cstdint>
#include <functional>
#include <string>

struct RmHostApi;

namespace CustomGatheringHub {

struct HookCallbacks {
    std::function<void(double dt)> on_frame;
    std::function<void(uint32_t area_ptr)> on_scene_enter;
    std::function<void(uint32_t area_ptr, uint32_t kind, uint8_t dest_location, uint8_t dest_sub)> on_scene_change;
};

class IRelinkBridge {
public:
    virtual ~IRelinkBridge() = default;

    virtual ErrorCode Initialize(const RmHostApi* api) = 0;
    virtual void Shutdown() = 0;
    virtual bool IsAttached() const noexcept = 0;

    virtual ErrorCode PollRuntimeSnapshot(NativeRuntimeSnapshot& out) = 0;
    virtual ErrorCode RequestSceneTransition(uint8_t target_location, uint8_t sub_area) = 0;

    virtual ErrorCode InstallHooks(const HookCallbacks& callbacks) = 0;
    virtual void RemoveHooks() = 0;

    virtual void Log(int level, const char* msg) const noexcept = 0;
    virtual bool HasTownApi() const noexcept { return false; }
};

class RelinkHostBridge : public IRelinkBridge {
public:
    // Verified MHGU 1.4.0 offsets relative to api->game_base(api).
    static constexpr uint32_t kOffsetGameControl = 0x188CA48u;
    static constexpr uint32_t kOffsetQuestSelector = 0x188AE38u;
    static constexpr uint32_t kOffsetLobby = 0x18979F0u;
    static constexpr uint32_t kOffsetMain = 0x2126498u;
    static constexpr uint32_t kOffsetNetwork = 0x18843F0u;

    static constexpr uint32_t kOffsetFnSceneEnter = 0x6BCAE8u;
    static constexpr uint32_t kOffsetFnSceneChange = 0x6BDFD0u;

    RelinkHostBridge() = default;
    ~RelinkHostBridge() override;

    ErrorCode Initialize(const RmHostApi* api) override;
    void Shutdown() override;
    bool IsAttached() const noexcept override { return api_ != nullptr; }

    ErrorCode PollRuntimeSnapshot(NativeRuntimeSnapshot& out) override;
    ErrorCode RequestSceneTransition(uint8_t target_location, uint8_t sub_area) override;

    ErrorCode InstallHooks(const HookCallbacks& callbacks) override;
    void RemoveHooks() override;

    void Log(int level, const char* msg) const noexcept override;
    bool HasTownApi() const noexcept override { return town_query_ != nullptr && town_request_ != nullptr; }

private:
    bool ReadU32(uint32_t addr, uint32_t& out) const noexcept;
    bool ReadU8(uint32_t addr, uint8_t& out) const noexcept;

    const RmHostApi* api_ = nullptr;
    uint32_t game_base_ = 0;
    uint32_t generation_ = 0;
    bool hooks_installed_ = false;
    int event_frame_handle_ = 0;
    int hook_enter_handle_ = 0;
    int hook_change_handle_ = 0;

    void* town_query_ = nullptr;
    void* town_request_ = nullptr;
    HookCallbacks callbacks_{};
};

} // namespace CustomGatheringHub
