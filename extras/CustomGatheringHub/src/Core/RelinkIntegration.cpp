#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include "CustomGatheringHub/Integration.hpp"

#include "CustomGatheringHub/HubManager.hpp"

#include "mod_native.h"
#include "mod_native_content.h"
#include "mod_native_lookup.h"

#include <cstring>

namespace CustomGatheringHub {
namespace {

HookCallbacks g_active_callbacks;

void HostFrameTrampoline(const RmHostApi* /*api*/, void* /*user*/, const char* /*name*/, double dt) {
    if (g_active_callbacks.on_frame) {
        g_active_callbacks.on_frame(dt);
    }
}

void SceneEnterHookTrampoline(RmCallHandle* call, const RmHostApi* api, void* /*user*/) {
    if (!g_active_callbacks.on_scene_enter) return;
    uint32_t area_ptr = 0;
    if (api && api->call_arg) {
        api->call_arg(api, call, 0, &area_ptr);
    }
    g_active_callbacks.on_scene_enter(area_ptr);
}

void SceneChangeHookTrampoline(RmCallHandle* call, const RmHostApi* api, void* /*user*/) {
    if (!g_active_callbacks.on_scene_change) return;
    uint32_t area_ptr = 0;
    if (api && api->call_arg) {
        api->call_arg(api, call, 0, &area_ptr);
    }
    uint32_t kind = 0;
    uint8_t dest_loc = 0xFF;
    uint8_t dest_sub = 0;
    if (api && api->guest_read_u32 && area_ptr != 0) {
        api->guest_read_u32(api, area_ptr + 0xCCu, &kind);
        uint32_t loc_word = 0;
        if (api->guest_read_u32(api, area_ptr + 0xC8u, &loc_word) == 0) {
            dest_loc = static_cast<uint8_t>(loc_word & 0xFFu);
            dest_sub = static_cast<uint8_t>((loc_word >> 8) & 0xFFu);
        }
    }
    g_active_callbacks.on_scene_change(area_ptr, kind, dest_loc, dest_sub);
}

} // namespace

RelinkHostBridge::~RelinkHostBridge() {
    Shutdown();
}

ErrorCode RelinkHostBridge::Initialize(const RmHostApi* api) {
    if (!api) {
        return ErrorCode::InvalidArgument;
    }
    if (api->version < 13 || !RM_HOST_HAS_FIELD(api, guest_read_u32) ||
        !RM_HOST_HAS_FIELD(api, game_base) || !api->guest_read_u32 || !api->game_base) {
        return ErrorCode::HostUnavailable;
    }
    const uint32_t base = api->game_base(api);
    if (base == 0) {
        return ErrorCode::HostUnavailable;
    }

    api_ = api;
    game_base_ = base;
    generation_ = 0;

    // Optional PR #79 Offline Towns exports (only used if host provides them).
    town_query_ = reinterpret_cast<void*>(rm_native_lookup(api_, "rm_native_town_query_v1"));
    town_request_ = reinterpret_cast<void*>(rm_native_lookup(api_, "rm_native_town_request_v1"));
    return ErrorCode::Ok;
}

void RelinkHostBridge::Shutdown() {
    RemoveHooks();
    api_ = nullptr;
    game_base_ = 0;
    town_query_ = nullptr;
    town_request_ = nullptr;
}

bool RelinkHostBridge::ReadU32(uint32_t addr, uint32_t& out) const noexcept {
    if (!api_ || !api_->guest_read_u32 || addr == 0) return false;
    return api_->guest_read_u32(api_, addr, &out) == 0;
}

bool RelinkHostBridge::ReadU8(uint32_t addr, uint8_t& out) const noexcept {
    if (!api_ || addr == 0) return false;
    if (api_->guest_read_bytes) {
        return api_->guest_read_bytes(api_, addr, &out, 1) == 0;
    }
    uint32_t word = 0;
    if (!ReadU32(addr & ~3u, word)) return false;
    const uint32_t shift = (addr & 3u) * 8u;
    out = static_cast<uint8_t>((word >> shift) & 0xFFu);
    return true;
}

ErrorCode RelinkHostBridge::PollRuntimeSnapshot(NativeRuntimeSnapshot& out) {
    out = NativeRuntimeSnapshot{};
    if (!api_ || game_base_ == 0) {
        return ErrorCode::HostUnavailable;
    }

    uint32_t game_ptr = 0;
    if (!ReadU32(game_base_ + kOffsetGameControl, game_ptr) || game_ptr == 0) {
        return ErrorCode::HostUnavailable;
    }

    uint32_t mode = 0;
    if (!ReadU32(game_ptr + 0x1Cu, mode)) {
        return ErrorCode::HostUnavailable;
    }

    out.valid = true;
    out.mode = mode;
    out.generation = generation_;

    const bool quest_mode = (mode == 5 || mode == 6 || mode == 8);
    out.is_quest = quest_mode;

    if (quest_mode) {
        ReadU8(game_ptr + 0x49u, out.area_id);
        out.is_gathering_hub = false;
        out.is_village = false;
    } else if (mode >= 2 && mode <= 4) {
        ReadU8(game_ptr + 0x4Cu, out.location_id);
        ReadU8(game_ptr + 0x4Du, out.area_id);
        ReadU8(game_ptr + 0x4Fu, out.prev_area_id);
        ReadU8(game_ptr + 0x50u, out.prev_location_id);
        out.is_gathering_hub = IsGatheringHubLocation(out.location_id);
        out.is_village = (out.location_id >= 1 && out.location_id <= 6);
    }

    // sMain scene stack inspection (defensive; never hardcodes unverified hub vtables).
    uint32_t main_ptr = 0;
    if (ReadU32(game_base_ + kOffsetMain, main_ptr) && main_ptr != 0) {
        uint32_t depth = 0;
        if (ReadU32(main_ptr + 14368u, depth) && depth >= 1 && depth <= 16) {
            out.scene_stack_depth = depth;
            uint32_t top = 0;
            if (ReadU32(main_ptr + 14376u + (depth - 1u) * 4u, top) && top != 0) {
                out.top_scene_addr = top;
                ReadU32(top + 0xB8u, out.top_scene_state);
            }
        }
    }

    // sLobby pending move command.
    uint32_t lobby_ptr = 0;
    if (ReadU32(game_base_ + kOffsetLobby, lobby_ptr) && lobby_ptr != 0) {
        ReadU32(lobby_ptr + 920u, out.move_command);
    }

    // sQuestSelector posted quest / departure flags.
    uint32_t selector_ptr = 0;
    if (ReadU32(game_base_ + kOffsetQuestSelector, selector_ptr) && selector_ptr != 0) {
        uint8_t dep_flags = 0;
        uint32_t posted = 0;
        ReadU8(selector_ptr + 0xD65u, dep_flags);
        ReadU32(selector_ptr + 0xD68u, posted);
        out.quest_active = ((dep_flags & 9u) != 0u) || (posted != 0u);
    }

    // sNetwork online state (reads pointer safely; does not invoke unverified stubs).
    uint32_t net_ptr = 0;
    if (ReadU32(game_base_ + kOffsetNetwork, net_ptr) && net_ptr != 0) {
        uint32_t net_flag = 0;
        if (ReadU32(net_ptr + 0x04u, net_flag)) {
            out.online = (net_flag != 0u);
        }
    }

    out.allow_interaction = out.is_gathering_hub &&
                            out.top_scene_addr != 0 &&
                            out.top_scene_state == 1u &&
                            out.move_command == 0u &&
                            !out.quest_active;
    return ErrorCode::Ok;
}

ErrorCode RelinkHostBridge::RequestSceneTransition(uint8_t target_location, uint8_t /*sub_area*/) {
    if (!api_ || game_base_ == 0) {
        return ErrorCode::HostUnavailable;
    }
    if (!IsGatheringHubLocation(target_location)) {
        // Offline Towns V1 (PR #79) only supports villages 1..=4.
        return ErrorCode::UnsupportedOperation;
    }
    // MHGUXX-Relink PR #79 town_request_v1 does not support Gathering Hubs (0 / 7),
    // and we intentionally do not write unverified hub warp commands to sLobby.
    return ErrorCode::UnsupportedOperation;
}

ErrorCode RelinkHostBridge::InstallHooks(const HookCallbacks& callbacks) {
    if (!api_) {
        return ErrorCode::HostUnavailable;
    }
    if (hooks_installed_) {
        return ErrorCode::Ok;
    }

    g_active_callbacks = callbacks;

    if (api_->event_add) {
        if (api_->event_add(api_, "host.frame", 0, HostFrameTrampoline, this, &event_frame_handle_) != 0) {
            event_frame_handle_ = 0;
        }
    }

    if (api_->hook_add_addr) {
        auto enter_wrapped = [](RmCallHandle* call, const RmHostApi* api, void* user) {
            auto* self = static_cast<RelinkHostBridge*>(user);
            if (self) ++self->generation_;
            SceneEnterHookTrampoline(call, api, user);
        };
        if (api_->hook_add_addr(api_, game_base_ + kOffsetFnSceneEnter, RM_HOOK_AFTER, 0,
                                enter_wrapped, this, 0, &hook_enter_handle_) != 0) {
            hook_enter_handle_ = 0;
        }
        if (api_->hook_add_addr(api_, game_base_ + kOffsetFnSceneChange, RM_HOOK_BEFORE, 0,
                                SceneChangeHookTrampoline, this, 0, &hook_change_handle_) != 0) {
            hook_change_handle_ = 0;
        }
    }

    hooks_installed_ = true;
    return ErrorCode::Ok;
}

void RelinkHostBridge::RemoveHooks() {
    if (!hooks_installed_) return;
    if (api_) {
        if (event_frame_handle_ != 0 && api_->event_remove) {
            api_->event_remove(api_, event_frame_handle_);
        }
        if (hook_enter_handle_ != 0 && api_->hook_remove) {
            api_->hook_remove(api_, hook_enter_handle_);
        }
        if (hook_change_handle_ != 0 && api_->hook_remove) {
            api_->hook_remove(api_, hook_change_handle_);
        }
    }
    event_frame_handle_ = 0;
    hook_enter_handle_ = 0;
    hook_change_handle_ = 0;
    g_active_callbacks = HookCallbacks{};
    hooks_installed_ = false;
}

void RelinkHostBridge::Log(int level, const char* msg) const noexcept {
    if (api_ && api_->log && msg) {
        api_->log(api_, level, msg);
    }
}

} // namespace CustomGatheringHub

// -----------------------------------------------------------------------------
// MHGUXX-Relink Runtime Mod Native Entry Points (ABI v17)
// -----------------------------------------------------------------------------
extern "C" {

static char g_rmod_err[256] = {};

RM_NATIVE_EXPORT uint32_t rmod_abi_min(void) { return 17u; }
RM_NATIVE_EXPORT uint32_t rmod_abi_max(void) { return 17u; }

RM_NATIVE_EXPORT const char* rmod_last_error(void) { return g_rmod_err; }

RM_NATIVE_EXPORT int rmod_init(const RmHostApi* api) {
    CustomGatheringHub::ErrorCode ec = CustomGatheringHub::HubManager::Instance().Initialize(api);
    if (ec != CustomGatheringHub::ErrorCode::Ok) {
        const std::string& msg = CustomGatheringHub::HubManager::Instance().GetLastError();
        std::strncpy(g_rmod_err, msg.c_str(), sizeof(g_rmod_err) - 1);
        g_rmod_err[sizeof(g_rmod_err) - 1] = '\0';
        return -1;
    }
    g_rmod_err[0] = '\0';
    return 0;
}

RM_NATIVE_EXPORT void rmod_shutdown(void) {
    CustomGatheringHub::HubManager::Instance().Shutdown();
    g_rmod_err[0] = '\0';
}

} // extern "C"
