#include "api.h"

#include <windows.h>

#include "src/supports/cs2/include/offsets/offsets.hpp"
#include "src/supports/cs2/include/schemas/client_dll.hpp"

// C_BaseEntity::m_fFlags 里的 FL_ONGROUND 位
static constexpr std::uint32_t FL_ONGROUND = 1u << 0;

static uintptr_t csClient = 0;
static uintptr_t* g_localPlayerPawn = nullptr;

// 注入后只初始化一次
bool InitApi() {
    csClient = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"client.dll"));
    if (!csClient) { return false; }

    g_localPlayerPawn = reinterpret_cast<uintptr_t*>(csClient + offsets::client::LocalPlayerPawn);
    return true;
}

// 本地玩家指针每局/每次重生都会变，指针内容必须每次重读
static uintptr_t LocalPawn() {
    if (!g_localPlayerPawn) { return 0; }
    return *g_localPlayerPawn;
}

void SetFov(int fov) {
    const uintptr_t pawnAddr = LocalPawn();
    if (!pawnAddr) { return; }

    auto* pawn = reinterpret_cast<client::C_BasePlayerPawn*>(pawnAddr);

    // m_pCameraServices 指向的实际是 CCSPlayer_CameraServices，
    // 而 m_iFOV 定义在它的基类 CCSPlayerBase_CameraServices 上（0x298）
    auto* camera = reinterpret_cast<client::CCSPlayerBase_CameraServices*>(pawn->m_pCameraServices());
    if (!camera) { return; }

    camera->m_iFOV() = static_cast<std::uint32_t>(fov);
}

bool IsOnGround() {
    const uintptr_t pawnAddr = LocalPawn();
    if (!pawnAddr) { return false; }

    // 偏移是各类里的绝对值，直接把 pawn 当 C_BaseEntity 用就行
    auto* entity = reinterpret_cast<client::C_BaseEntity*>(pawnAddr);
    return (entity->m_fFlags() & FL_ONGROUND) != 0;
}
