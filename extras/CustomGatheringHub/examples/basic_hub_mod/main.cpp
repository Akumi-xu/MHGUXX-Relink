#include "CustomGatheringHub/CustomGatheringHub.hpp"
#include "../../tests/MockRelinkHost.hpp"

#include <cstdio>

int main(int argc, char** argv) {
    const char* config_path = (argc > 1) ? argv[1] : "hub_config.json";

    MockRelinkHost host;
    auto& hub_mgr = CustomGatheringHub::HubManager::Instance();

    if (hub_mgr.Initialize(&host.api) != CustomGatheringHub::ErrorCode::Ok) {
        std::printf("Init failed: %s\n", hub_mgr.GetLastError().c_str());
        return 1;
    }

    hub_mgr.Events().Subscribe(
        CustomGatheringHub::HubEventType::OnHubEnter,
        [](const CustomGatheringHub::HubEventData& e) {
            std::printf("[Event] Entered hub='%s' scene='%s'\n", e.hub_id.c_str(), e.scene_id.c_str());
        },
        "example_mod");

    hub_mgr.Events().Subscribe(
        CustomGatheringHub::HubEventType::OnHubExit,
        [](const CustomGatheringHub::HubEventData& e) {
            std::printf("[Event] Exited hub='%s' scene='%s'\n", e.hub_id.c_str(), e.scene_id.c_str());
        },
        "example_mod");

    std::string hub_id;
    auto ec = hub_mgr.RegisterHubFromFile(config_path, &hub_id);
    if (ec != CustomGatheringHub::ErrorCode::Ok) {
        std::printf("RegisterHubFromFile failed: %s (%s)\n",
                    CustomGatheringHub::ErrorCodeToString(ec),
                    hub_mgr.GetLastError().c_str());
        hub_mgr.Shutdown();
        return 1;
    }

    CustomGatheringHub::ObjectDescriptor board;
    board.id = "quest_board_01";
    board.hub_id = hub_id;
    board.name = "Hub Quest Board";
    board.type = CustomGatheringHub::ObjectType::Interactive;
    board.interactive = true;
    hub_mgr.Objects().RegisterObject(board);

    // Simulate entering the Hunters Hub (location=0, area=0, state=1)
    host.SetScene(2, 0, 0, 1);
    host.FireSceneEnter();
    std::printf("InHub=%d Loaded=%d CanInteract=%d Scene=%s\n",
                hub_mgr.IsInGatheringHub() ? 1 : 0,
                hub_mgr.IsCurrentHubLoaded() ? 1 : 0,
                hub_mgr.IsInteractionAllowed() ? 1 : 0,
                hub_mgr.GetCurrentSceneId().c_str());

    // Simulate returning to Bherna Village (location=1)
    host.SetScene(2, 1, 0, 1);
    host.FireFrame();

    hub_mgr.Shutdown();
    std::printf("Example completed cleanly.\n");
    return 0;
}
