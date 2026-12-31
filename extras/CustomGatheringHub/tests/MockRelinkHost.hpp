#pragma once

#include "CustomGatheringHub/Integration.hpp"
#include "mod_native.h"

#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

// Simulates MHGU 1.4.0 guest memory layout with the verified offsets used by
// MHGUXX-Relink runtime/gu/src/town.rs and bindings/src/scene/runtime.rs.
struct MockRelinkHost {
    static constexpr uint32_t kGameBase = 0x00200000u;
    static constexpr uint32_t kGameCtrlPtr = 0x04000000u;
    static constexpr uint32_t kLobbyPtr = 0x04001000u;
    static constexpr uint32_t kMainPtr = 0x04002000u;
    static constexpr uint32_t kSceneTopPtr = 0x04008000u;
    static constexpr uint32_t kSelectorPtr = 0x04009000u;
    static constexpr uint32_t kNetworkPtr = 0x0400A000u;

    std::unordered_map<uint32_t, uint8_t> mem;
    RmHostApi api{};
    int hook_count = 0;
    int event_count = 0;
    int next_handle = 1;
    std::vector<int> active_hooks;
    std::vector<int> active_events;
    RmEventFn frame_cb = nullptr;
    void* frame_user = nullptr;
    RmHookFn enter_cb = nullptr;
    void* enter_user = nullptr;

    static MockRelinkHost* Self(const RmHostApi* a) {
        return a ? static_cast<MockRelinkHost*>(a->ctx) : nullptr;
    }

    void WriteU8(uint32_t addr, uint8_t v) { mem[addr] = v; }
    void WriteU32(uint32_t addr, uint32_t v) {
        for (uint32_t i = 0; i < 4; ++i) {
            mem[addr + i] = static_cast<uint8_t>((v >> (i * 8)) & 0xFFu);
        }
    }
    uint32_t ReadU32(uint32_t addr) const {
        uint32_t v = 0;
        for (uint32_t i = 0; i < 4; ++i) {
            auto it = mem.find(addr + i);
            if (it != mem.end()) v |= static_cast<uint32_t>(it->second) << (i * 8);
        }
        return v;
    }

    void SetupDefaultPointers() {
        WriteU32(kGameBase + CustomGatheringHub::RelinkHostBridge::kOffsetGameControl, kGameCtrlPtr);
        WriteU32(kGameBase + CustomGatheringHub::RelinkHostBridge::kOffsetLobby, kLobbyPtr);
        WriteU32(kGameBase + CustomGatheringHub::RelinkHostBridge::kOffsetMain, kMainPtr);
        WriteU32(kGameBase + CustomGatheringHub::RelinkHostBridge::kOffsetQuestSelector, kSelectorPtr);
        WriteU32(kGameBase + CustomGatheringHub::RelinkHostBridge::kOffsetNetwork, kNetworkPtr);

        // Scene stack depth = 1, top = kSceneTopPtr, state = 1 (active/walkable)
        WriteU32(kMainPtr + 14368u, 1u);
        WriteU32(kMainPtr + 14376u, kSceneTopPtr);
        WriteU32(kSceneTopPtr + 0xB8u, 1u);
        WriteU32(kLobbyPtr + 920u, 0u);
        WriteU8(kSelectorPtr + 0xD65u, 0u);
        WriteU32(kSelectorPtr + 0xD68u, 0u);
        WriteU32(kNetworkPtr + 0x04u, 0u);
    }

    void SetScene(uint32_t mode, uint8_t location, uint8_t area, uint32_t scene_state = 1u) {
        WriteU32(kGameCtrlPtr + 0x1Cu, mode);
        WriteU8(kGameCtrlPtr + 0x4Cu, location);
        WriteU8(kGameCtrlPtr + 0x4Du, area);
        WriteU32(kSceneTopPtr + 0xB8u, scene_state);
    }

    void SetMoveCommand(uint32_t cmd) { WriteU32(kLobbyPtr + 920u, cmd); }
    void SetQuestActive(bool active) { WriteU32(kSelectorPtr + 0xD68u, active ? 1u : 0u); }
    void SetOnline(bool online) { WriteU32(kNetworkPtr + 0x04u, online ? 1u : 0u); }

    void FireFrame(double dt = 0.016) {
        if (frame_cb) frame_cb(&api, frame_user, "host.frame", dt);
    }

    void FireSceneEnter() {
        if (enter_cb) enter_cb(nullptr, &api, enter_user);
    }

    MockRelinkHost() {
        std::memset(&api, 0, sizeof(api));
        api.size = sizeof(RmHostApi);
        api.version = RM_NATIVE_API_VERSION;
        api.ctx = this;

        api.game_base = [](const RmHostApi*) -> uint32_t { return kGameBase; };
        api.guest_read_u32 = [](const RmHostApi* a, uint32_t addr, uint32_t* out) -> int {
            auto* s = Self(a);
            if (!s || !out || addr == 0) return -1;
            *out = s->ReadU32(addr);
            return 0;
        };
        api.guest_read_bytes = [](const RmHostApi* a, uint32_t addr, void* out, int len) -> int {
            auto* s = Self(a);
            if (!s || !out || len < 0 || addr == 0) return -1;
            auto* dst = static_cast<uint8_t*>(out);
            for (int i = 0; i < len; ++i) {
                auto it = s->mem.find(addr + static_cast<uint32_t>(i));
                dst[i] = (it != s->mem.end()) ? it->second : 0;
            }
            return 0;
        };
        api.event_add = [](const RmHostApi* a, const char* name, int, RmEventFn fn, void* user, int* out_h) -> int {
            auto* s = Self(a);
            if (!s || !name || !fn) return -1;
            int h = s->next_handle++;
            s->active_events.push_back(h);
            s->event_count++;
            if (std::strcmp(name, "host.frame") == 0) {
                s->frame_cb = fn;
                s->frame_user = user;
            }
            if (out_h) *out_h = h;
            return 0;
        };
        api.event_remove = [](const RmHostApi* a, int h) -> int {
            auto* s = Self(a);
            if (!s) return -1;
            for (auto it = s->active_events.begin(); it != s->active_events.end(); ++it) {
                if (*it == h) {
                    s->active_events.erase(it);
                    if (s->frame_cb) { s->frame_cb = nullptr; s->frame_user = nullptr; }
                    return 0;
                }
            }
            return -1;
        };
        api.hook_add_addr = [](const RmHostApi* a, uint32_t addr, int, int, RmHookFn fn, void* user, int, int* out_h) -> int {
            auto* s = Self(a);
            if (!s || !fn) return -1;
            int h = s->next_handle++;
            s->active_hooks.push_back(h);
            s->hook_count++;
            if (addr == kGameBase + CustomGatheringHub::RelinkHostBridge::kOffsetFnSceneEnter) {
                s->enter_cb = fn;
                s->enter_user = user;
            }
            if (out_h) *out_h = h;
            return 0;
        };
        api.hook_remove = [](const RmHostApi* a, int h) -> int {
            auto* s = Self(a);
            if (!s) return -1;
            for (auto it = s->active_hooks.begin(); it != s->active_hooks.end(); ++it) {
                if (*it == h) {
                    s->active_hooks.erase(it);
                    return 0;
                }
            }
            return -1;
        };
        api.log = [](const RmHostApi*, int, const char*) {};

        SetupDefaultPointers();
        SetScene(2, 1, 0, 1); // Start in Bherna Village (not a Gathering Hub)
    }
};
