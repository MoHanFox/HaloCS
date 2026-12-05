#include "api.h"

#include <windows.h>

#include "../../supports/cs2/offsets.hpp"
#include "../../supports/cs2/client_dll.hpp"

static uintptr_t client = 0;
static uintptr_t* g_localPlayerPawn = nullptr;

// 注入后只初始化一次
bool InitApi() {
    client = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"client.dll"));
    if (!client) { return false; }

    g_localPlayerPawn = reinterpret_cast<uintptr_t*>(client + cs2_dumper::offsets::client_dll::dwLocalPlayerPawn);
    return true;
}

void SetFov(int fov) {
    if (!g_localPlayerPawn) { return; }

    // dwLocalPlayerPawn 是每局/每次重生都会变的，指针内容要每帧重读
    auto pawn = *g_localPlayerPawn;
    if (!pawn) { return; }

    auto camera = *reinterpret_cast<uintptr_t*>(pawn + cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_pCameraServices);
    if (!camera) { return; }

    *reinterpret_cast<int*>(camera + cs2_dumper::schemas::client_dll::CCSPlayerBase_CameraServices::m_iFOV) = fov;
}
