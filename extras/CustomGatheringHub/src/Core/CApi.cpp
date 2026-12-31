#include "CustomGatheringHub/CApi.h"

#include "CustomGatheringHub/HubManager.hpp"
#include "CustomGatheringHub/ObjectManager.hpp"

#include <cstring>

namespace {

using namespace CustomGatheringHub;

int32_t CopyStringOut(const std::string& src, char* out_buf, uint32_t buf_cap) {
    if (!out_buf || buf_cap == 0) {
        return -static_cast<int32_t>(ErrorCode::InvalidArgument);
    }
    const size_t n = (src.size() < buf_cap - 1) ? src.size() : (buf_cap - 1);
    if (n > 0) {
        std::memcpy(out_buf, src.data(), n);
    }
    out_buf[n] = '\0';
    return static_cast<int32_t>(n);
}

int32_t CghIsInitialized(void) {
    return HubManager::Instance().IsInitialized() ? 1 : 0;
}

int32_t CghRegisterHubJson(const char* json_utf8) {
    if (!json_utf8) return static_cast<int32_t>(ErrorCode::InvalidArgument);
    return static_cast<int32_t>(HubManager::Instance().RegisterHubFromJson(json_utf8));
}

int32_t CghUnregisterHub(const char* hub_id) {
    if (!hub_id) return static_cast<int32_t>(ErrorCode::InvalidArgument);
    return static_cast<int32_t>(HubManager::Instance().UnregisterHub(hub_id));
}

int32_t CghHasHub(const char* hub_id) {
    if (!hub_id) return 0;
    return HubManager::Instance().HasHub(hub_id) ? 1 : 0;
}

uint32_t CghHubCount(void) {
    return static_cast<uint32_t>(HubManager::Instance().GetAllHubs().size());
}

int32_t CghIsInGatheringHub(void) {
    return HubManager::Instance().IsInGatheringHub() ? 1 : 0;
}

int32_t CghIsCurrentHubLoaded(void) {
    return HubManager::Instance().IsCurrentHubLoaded() ? 1 : 0;
}

int32_t CghIsInteractionAllowed(void) {
    return HubManager::Instance().IsInteractionAllowed() ? 1 : 0;
}

int32_t CghGetCurrentHubId(char* out_buf, uint32_t buf_cap) {
    Hub* cur = HubManager::Instance().GetCurrentHub();
    return CopyStringOut(cur ? cur->GetId() : std::string{}, out_buf, buf_cap);
}

int32_t CghGetCurrentSceneId(char* out_buf, uint32_t buf_cap) {
    return CopyStringOut(HubManager::Instance().GetCurrentSceneId(), out_buf, buf_cap);
}

int32_t CghGetCurrentHubState(void) {
    return static_cast<int32_t>(HubManager::Instance().GetCurrentHubState());
}

int32_t CghLoadScene(const char* hub_id) {
    if (!hub_id) return static_cast<int32_t>(ErrorCode::InvalidArgument);
    auto snap = HubManager::Instance().GetRuntimeSnapshot();
    return static_cast<int32_t>(HubManager::Instance().Scenes().LoadScene(hub_id, snap, 0));
}

int32_t CghUnloadScene(const char* hub_id) {
    if (!hub_id) return static_cast<int32_t>(ErrorCode::InvalidArgument);
    return static_cast<int32_t>(HubManager::Instance().Scenes().UnloadScene(hub_id, 0));
}

int32_t CghSwitchScene(const char* target_hub_id) {
    if (!target_hub_id) return static_cast<int32_t>(ErrorCode::InvalidArgument);
    auto snap = HubManager::Instance().GetRuntimeSnapshot();
    return static_cast<int32_t>(HubManager::Instance().Scenes().SwitchScene(target_hub_id, snap, 0));
}

int32_t CghSupportsNativeDynamicSpawn(uint32_t object_type) {
    return ObjectManager::SupportsNativeDynamicSpawn(static_cast<ObjectType>(object_type)) ? 1 : 0;
}

const char* CghErrorToString(int32_t error_code) {
    return ErrorCodeToString(static_cast<ErrorCode>(error_code));
}

const char* CghGetLastError(void) {
    return HubManager::Instance().GetLastError().c_str();
}

const CghApiV1 kCghApiTable = {
    sizeof(CghApiV1),
    CGH_C_API_VERSION,
    CghIsInitialized,
    CghRegisterHubJson,
    CghUnregisterHub,
    CghHasHub,
    CghHubCount,
    CghIsInGatheringHub,
    CghIsCurrentHubLoaded,
    CghIsInteractionAllowed,
    CghGetCurrentHubId,
    CghGetCurrentSceneId,
    CghGetCurrentHubState,
    CghLoadScene,
    CghUnloadScene,
    CghSwitchScene,
    CghSupportsNativeDynamicSpawn,
    CghErrorToString,
    CghGetLastError,
};

} // namespace

extern "C" CGH_EXPORT const CghApiV1* cgh_get_api_v1(void) {
    return &kCghApiTable;
}
