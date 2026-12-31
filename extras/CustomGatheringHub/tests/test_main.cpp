#include "CustomGatheringHub/CustomGatheringHub.hpp"
#include "MockRelinkHost.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace CustomGatheringHub;

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, msg)                                                              \
    do {                                                                              \
        if (cond) {                                                                   \
            ++g_passed;                                                               \
        } else {                                                                      \
            ++g_failed;                                                               \
            std::printf("FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg);               \
        }                                                                             \
    } while (0)

static HubConfig MakeTestHub(const std::string& id, const std::string& scene_id, uint8_t carrier = 0) {
    HubConfig cfg;
    cfg.id = id;
    cfg.name = "Test Hub " + id;
    cfg.enabled = true;
    cfg.scene.scene_id = scene_id;
    cfg.scene.load_on_demand = true;
    cfg.scene.carrier_location_id = carrier;
    cfg.scene.sub_area = 0;
    return cfg;
}

static void TestBasicAndConfig() {
    std::printf("== [7.1] Basic & Config Tests ==\n");
    MockRelinkHost host;
    auto& mgr = HubManager::Instance();

    // Calling before init must fail cleanly
    CHECK(!mgr.IsInitialized(), "Initially uninitialized");
    CHECK(mgr.RegisterHub(MakeTestHub("pre", "s0")) == ErrorCode::NotInitialized,
          "Register before init returns NotInitialized");

    // Failed init with null API & recovery
    CHECK(mgr.Initialize(nullptr) == ErrorCode::InvalidArgument, "Null API init rejected");
    CHECK(!mgr.IsInitialized(), "Still uninitialized after failed init");

    // Normal init
    CHECK(mgr.Initialize(&host.api) == ErrorCode::Ok, "Init with mock RmHostApi v17 succeeds");
    CHECK(mgr.IsInitialized(), "IsInitialized is true");
    CHECK(mgr.Initialize(&host.api) == ErrorCode::AlreadyInitialized, "Double init rejected");
    CHECK(host.hook_count == 2, "Installed enter and change hooks");
    CHECK(host.event_count == 1, "Installed host.frame event");

    // Register, query, duplicate rejection
    int reg_events = 0, unreg_events = 0;
    auto sub_reg = mgr.Events().Subscribe(HubEventType::OnHubRegistered,
        [&](const HubEventData&) { ++reg_events; }, "basic_test");
    auto sub_unreg = mgr.Events().Subscribe(HubEventType::OnHubUnregistered,
        [&](const HubEventData&) { ++unreg_events; }, "basic_test");
    CHECK(sub_reg.ok() && sub_unreg.ok(), "Event subscriptions succeeded");

    CHECK(mgr.RegisterHub(MakeTestHub("hub_01", "v00_custom_01", 0)) == ErrorCode::Ok, "Register hub_01");
    CHECK(reg_events == 1, "OnHubRegistered fired once");
    CHECK(mgr.HasHub("hub_01"), "HasHub(hub_01) is true");
    CHECK(!mgr.HasHub("missing"), "HasHub(missing) is false");
    CHECK(mgr.GetHub("hub_01") != nullptr, "GetHub(hub_01) non-null");
    CHECK(mgr.GetHub("missing") == nullptr, "GetHub(missing) returns null");
    CHECK(mgr.RegisterHub(MakeTestHub("hub_01", "dup", 0)) == ErrorCode::AlreadyExists, "Duplicate hub rejected");
    CHECK(mgr.GetAllHubs().size() == 1, "Hub count is 1");

    // JSON parsing: valid, missing defaults, invalid syntax, invalid carrier
    std::string json_id;
    const char* valid_json = R"({
        "id": "custom_gathering_hub_02",
        "name": "Elder Hall",
        "enabled": true,
        "scene": { "scene_id": "v07_elder_hall", "load_on_demand": true, "carrier_location_id": 7 },
        "features": { "npc_support": true, "object_support": true, "event_support": true }
    })";
    CHECK(mgr.RegisterHubFromJson(valid_json, &json_id) == ErrorCode::Ok, "Register valid JSON hub");
    CHECK(json_id == "custom_gathering_hub_02", "Parsed JSON id matches");

    auto defaults_res = ParseHubConfigJson(R"({"id":"min_hub"})");
    CHECK(defaults_res.ok() && defaults_res.value.enabled && defaults_res.value.scene.load_on_demand &&
          defaults_res.value.features.npc_support && defaults_res.value.scene.carrier_location_id == 0,
          "Missing JSON fields apply defaults");

    auto bad_json = ParseHubConfigJson("{not valid json");
    CHECK(bad_json.error == ErrorCode::ConfigParseError, "Malformed JSON returns ConfigParseError");

    auto bad_carrier = ParseHubConfigJson(R"({"id":"bad_hub","scene":{"carrier_location_id":3}})");
    CHECK(bad_carrier.error == ErrorCode::ConfigValidationError, "Non-hub carrier rejected");

    // Unregister existing & missing
    CHECK(mgr.UnregisterHub("hub_01") == ErrorCode::Ok, "Unregister hub_01");
    CHECK(unreg_events == 1, "OnHubUnregistered fired once");
    CHECK(mgr.UnregisterHub("hub_01") == ErrorCode::NotFound, "Unregister missing returns NotFound");

    mgr.Shutdown();
    CHECK(!mgr.IsInitialized(), "Shutdown clears initialized flag");
    CHECK(host.active_hooks.empty() && host.active_events.empty(), "Shutdown removes all hooks and events");
}

static void TestSceneLifecycle() {
    std::printf("== [7.2] Scene Lifecycle Tests ==\n");
    MockRelinkHost host;
    auto& mgr = HubManager::Instance();
    CHECK(mgr.Initialize(&host.api) == ErrorCode::Ok, "Init for scene tests");

    int enter_cnt = 0, exit_cnt = 0, load_start = 0, load_done = 0, unload_cnt = 0, state_cnt = 0;
    mgr.Events().Subscribe(HubEventType::OnHubEnter, [&](const HubEventData&) { ++enter_cnt; });
    mgr.Events().Subscribe(HubEventType::OnHubExit, [&](const HubEventData&) { ++exit_cnt; });
    mgr.Events().Subscribe(HubEventType::OnHubLoadStart, [&](const HubEventData&) { ++load_start; });
    mgr.Events().Subscribe(HubEventType::OnHubLoadComplete, [&](const HubEventData&) { ++load_done; });
    mgr.Events().Subscribe(HubEventType::OnHubUnload, [&](const HubEventData&) { ++unload_cnt; });
    mgr.Events().Subscribe(HubEventType::OnHubStateChanged, [&](const HubEventData&) { ++state_cnt; });

    CHECK(mgr.RegisterHub(MakeTestHub("hunters_hub", "v00_hub", 0)) == ErrorCode::Ok, "Register hunters_hub");
    CHECK(mgr.RegisterHub(MakeTestHub("hunters_pub", "v07_pub", 7)) == ErrorCode::Ok, "Register hunters_pub");

    HubConfig disabled = MakeTestHub("disabled_hub", "v00_off", 0);
    disabled.enabled = false;
    CHECK(mgr.RegisterHub(disabled) == ErrorCode::Ok, "Register disabled hub");

    // Start in Bherna village
    CHECK(!mgr.IsInGatheringHub(), "Not in hub while in Bherna");
    CHECK(!mgr.IsInteractionAllowed(), "Interaction disallowed in village");

    // Attempt loading disabled hub
    CHECK(mgr.Scenes().LoadScene("disabled_hub", mgr.GetRuntimeSnapshot(), 1) == ErrorCode::InvalidState,
          "Loading disabled hub fails with InvalidState");

    // Enter Hunters Hub (location=0, area=0, state=1)
    host.SetScene(2, 0, 0, 1);
    host.FireSceneEnter();
    CHECK(mgr.IsInGatheringHub(), "In Gathering Hub at location=0");
    CHECK(mgr.IsCurrentHubLoaded(), "Current hub is loaded");
    CHECK(mgr.IsCurrentSceneLoaded(), "Current scene is loaded");
    CHECK(mgr.IsInteractionAllowed(), "Interaction allowed when walkable");
    CHECK(mgr.GetCurrentSceneId() == "v00_hub", "Current scene id matches registered hub");
    CHECK(enter_cnt == 1 && load_start == 1 && load_done == 1, "Enter & load events fired once");

    // Duplicate load blocked
    CHECK(mgr.Scenes().LoadScene("hunters_hub", mgr.GetRuntimeSnapshot(), 2) == ErrorCode::AlreadyExists,
          "Duplicate scene load rejected");

    // Same frame tick must NOT duplicate OnHubEnter
    host.FireFrame();
    host.FireFrame();
    CHECK(enter_cnt == 1, "Repeated ticks do not duplicate OnHubEnter");

    // Quest active blocks interaction & scene switch
    host.SetQuestActive(true);
    CHECK(!mgr.IsInteractionAllowed(), "Interaction disallowed when quest active");
    CHECK(mgr.Scenes().SwitchScene("hunters_pub", mgr.GetRuntimeSnapshot(), 3) == ErrorCode::QuestActive,
          "Switch blocked when quest active");
    host.SetQuestActive(false);

    // Online blocks scene switch
    host.SetOnline(true);
    CHECK(mgr.Scenes().SwitchScene("hunters_pub", mgr.GetRuntimeSnapshot(), 4) == ErrorCode::OnlineRestricted,
          "Switch blocked when online");
    host.SetOnline(false);

    // Busy move command blocks scene switch
    host.SetMoveCommand(5);
    CHECK(mgr.Scenes().SwitchScene("hunters_pub", mgr.GetRuntimeSnapshot(), 5) == ErrorCode::SceneBusy,
          "Switch blocked when move command busy");
    host.SetMoveCommand(0);

    // Reload / re-enter same hub (generation increments)
    host.FireSceneEnter();
    CHECK(exit_cnt == 0 && unload_cnt == 1 && enter_cnt == 2, "Re-enter increments generation and reloads");

    // Switch to Hunters Pub (location=7)
    host.SetScene(2, 7, 0, 1);
    host.FireFrame();
    CHECK(mgr.GetCurrentSceneId() == "v07_pub", "Switched to Hunters Pub");
    CHECK(exit_cnt == 1 && enter_cnt == 3, "Exit old hub and enter new hub fired");

    // Exit to Quest mode (mode=5)
    host.SetScene(5, 0, 1, 1);
    host.FireFrame();
    CHECK(!mgr.IsInGatheringHub(), "Quest mode is not a Gathering Hub");
    CHECK(mgr.GetCurrentHub() == nullptr, "Current hub is null in quest");
    CHECK(exit_cnt == 2, "Exit event fired when entering quest");
    CHECK(state_cnt > 0, "State changed events emitted");

    mgr.Shutdown();
}

static void TestStabilityAndObjects() {
    std::printf("== [7.3] Stability, Threading & Object Tests ==\n");
    MockRelinkHost host;
    auto& mgr = HubManager::Instance();
    CHECK(mgr.Initialize(&host.api) == ErrorCode::Ok, "Init for stability tests");
    CHECK(mgr.RegisterHub(MakeTestHub("obj_hub", "v00_obj", 0)) == ErrorCode::Ok, "Register obj_hub");

    // Duplicate subscription tag rejected
    auto s1 = mgr.Events().Subscribe(HubEventType::OnHubEnter, [](const HubEventData&) {}, "mod_a");
    auto s2 = mgr.Events().Subscribe(HubEventType::OnHubEnter, [](const HubEventData&) {}, "mod_a");
    CHECK(s1.ok() && s2.error == ErrorCode::AlreadyExists, "Duplicate subscription tag rejected");

    // Destroyed object lifetime guard safety
    int guard_calls = 0;
    {
        auto owner = std::make_shared<int>(42);
        auto gs = mgr.Events().Subscribe(HubEventType::OnObjectRegistered,
            [&](const HubEventData&) { ++guard_calls; }, "guarded", owner);
        CHECK(gs.ok(), "Guarded subscription registered");
    } // owner destroyed here

    // Re-entrant unsubscribe during dispatch
    SubscriptionId self_sub = 0;
    int reentrant_calls = 0;
    auto rs = mgr.Events().Subscribe(HubEventType::OnObjectRegistered, [&](const HubEventData&) {
        ++reentrant_calls;
        mgr.Events().Unsubscribe(self_sub);
    }, "reentrant");
    CHECK(rs.ok(), "Re-entrant subscription ok");
    self_sub = rs.value;

    // Register object (NPC)
    ObjectDescriptor npc;
    npc.id = "guild_gal_01";
    npc.hub_id = "obj_hub";
    npc.name = "Guild Gal";
    npc.type = ObjectType::Npc;
    npc.interactive = true;
    CHECK(mgr.Objects().RegisterObject(npc) == ErrorCode::Ok, "Register NPC object");
    CHECK(guard_calls == 0, "Expired weak_ptr guard prevented callback");
    CHECK(reentrant_calls == 1, "Re-entrant subscriber invoked once");

    // Duplicate object rejected
    CHECK(mgr.Objects().RegisterObject(npc) == ErrorCode::AlreadyExists, "Duplicate object rejected");

    // Honest native dynamic spawn capability
    CHECK(!ObjectManager::SupportsNativeDynamicSpawn(ObjectType::Npc), "Honest: no native dynamic NPC spawn");
    CHECK(!ObjectManager::SupportsNativeDynamicSpawn(ObjectType::Decoration), "Honest: no native dynamic deco spawn");
    CHECK(mgr.Objects().RequestNativeDynamicSpawn("guild_gal_01") == ErrorCode::UnsupportedOperation,
          "RequestNativeDynamicSpawn returns UnsupportedOperation");

    // Object state follows hub scene lifecycle
    CHECK(mgr.Objects().GetObjectState("guild_gal_01").value == ObjectState::Registered, "Object starts Registered");
    host.SetScene(2, 0, 0, 1);
    host.FireSceneEnter();
    CHECK(mgr.Objects().GetObjectState("guild_gal_01").value == ObjectState::Active, "Object becomes Active on hub load");
    host.SetScene(2, 1, 0, 1);
    host.FireFrame();
    CHECK(mgr.Objects().GetObjectState("guild_gal_01").value == ObjectState::Inactive, "Object becomes Inactive on hub unload");

    // Cross-thread rejection
    ErrorCode thread_ec = ErrorCode::Ok;
    std::thread worker([&]() {
        thread_ec = mgr.RegisterHub(MakeTestHub("off_thread", "v00_bad", 0));
    });
    worker.join();
    CHECK(thread_ec == ErrorCode::WrongThread, "Off-thread RegisterHub returns WrongThread");

    // Multi-mod shared C API check
    const CghApiV1* capi = cgh_get_api_v1();
    CHECK(capi != nullptr && capi->version == CGH_C_API_VERSION && capi->size == sizeof(CghApiV1),
          "C ABI table valid");
    CHECK(capi->is_initialized() == 1 && capi->has_hub("obj_hub") == 1, "C ABI sees same HubManager state");
    CHECK(capi->supports_native_dynamic_spawn(0) == 0, "C ABI reports no native dynamic spawn");

    mgr.Shutdown();
}

#ifdef _WIN32
static void TestDynamicDllCompatibility(const char* dll_path) {
    std::printf("== [7.4] DLL Dynamic Load Compatibility Tests ==\n");
    HMODULE mod = LoadLibraryA(dll_path);
    CHECK(mod != nullptr, "LoadLibraryA(custom_gathering_hub.dll) succeeded");
    if (!mod) return;

    using RmodInitFn = int (*)(const RmHostApi*);
    using RmodShutdownFn = void (*)();
    using RmodAbiFn = uint32_t (*)();

    auto p_init = reinterpret_cast<RmodInitFn>(GetProcAddress(mod, "rmod_init"));
    auto p_shutdown = reinterpret_cast<RmodShutdownFn>(GetProcAddress(mod, "rmod_shutdown"));
    auto p_abi_min = reinterpret_cast<RmodAbiFn>(GetProcAddress(mod, "rmod_abi_min"));
    auto p_abi_max = reinterpret_cast<RmodAbiFn>(GetProcAddress(mod, "rmod_abi_max"));
    auto p_capi = reinterpret_cast<CghGetApiV1Fn>(GetProcAddress(mod, "cgh_get_api_v1"));

    CHECK(p_init && p_shutdown && p_abi_min && p_abi_max && p_capi, "All DLL exports resolved");
    if (p_init && p_shutdown && p_abi_min && p_abi_max && p_capi) {
        CHECK(p_abi_min() == 17u && p_abi_max() == 17u, "DLL reports ABI v17");

        MockRelinkHost host;
        CHECK(p_init(&host.api) == 0, "DLL rmod_init succeeded");

        const CghApiV1* capi = p_capi();
        CHECK(capi && capi->is_initialized() == 1, "DLL C API initialized");
        CHECK(capi->register_hub_json(R"({"id":"dll_hub","name":"DLL Hub","scene":{"scene_id":"v00_dll","carrier_location_id":0}})") == 0,
              "DLL registered hub via C API");

        host.SetScene(2, 0, 0, 1);
        host.FireFrame();
        CHECK(capi->is_in_gathering_hub() == 1 && capi->is_interaction_allowed() == 1,
              "DLL detects live Gathering Hub state via guest memory");

        char buf[64] = {};
        CHECK(capi->get_current_hub_id(buf, sizeof(buf)) > 0 && std::string(buf) == "dll_hub",
              "DLL returns current hub id");

        p_shutdown();
        CHECK(capi->is_initialized() == 0, "DLL rmod_shutdown cleaned up");
    }

    FreeLibrary(mod);
}
#endif

int main(int argc, char** argv) {
    TestBasicAndConfig();
    TestSceneLifecycle();
    TestStabilityAndObjects();
#ifdef _WIN32
    if (argc > 1) {
        TestDynamicDllCompatibility(argv[1]);
    }
#endif
    std::printf("\nSUMMARY: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
