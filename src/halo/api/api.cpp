#include "api.h"

#include <windows.h>

#include "src/halo/utils/memory/Pointer.h"
#include "src/supports/cs2/include/engine/ccsgoinput.h"
#include "src/supports/cs2/include/impl/entity_system.hpp"
#include "src/supports/cs2/include/offsets/offsets.hpp"
#include "src/supports/cs2/include/schemas/client_dll.hpp"

// C_BaseEntity::m_fFlags 里的 FL_ONGROUND 位
static constexpr std::uint32_t FL_ONGROUND = 1u << 0;

// CCSGOInput 单例里帧输入历史的位置（来自 CreateMove 的反编译）：
//   +0xBD8  条数
//   +0xBE0  数组指针，每条 0x60 字节
static constexpr std::ptrdiff_t kInputHistoryCount = 0xBD8;
static constexpr std::ptrdiff_t kInputHistoryArray = 0xBE0;
static constexpr std::ptrdiff_t kInputHistoryStride = 0x60;
static constexpr int kMaxInputHistory = 64;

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

// 本地玩家的 C_BaseEntity，拿不到返回 nullptr
static client::C_BaseEntity* LocalEntity() {
    const uintptr_t pawnAddr = LocalPawn();
    if (!pawnAddr) { return nullptr; }

    return reinterpret_cast<client::C_BaseEntity*>(pawnAddr);
}

void SetFov(int fov) {
    auto* pawn = LocalEntity();
    if (!pawn) { return; }

    // m_pCameraServices 指向的实际是 CCSPlayer_CameraServices，
    // 而 m_iFOV 定义在它的基类 CCSPlayerBase_CameraServices 上（0x298）
    auto* camera = reinterpret_cast<client::CCSPlayerBase_CameraServices*>(
            reinterpret_cast<client::C_BasePlayerPawn*>(pawn)->m_pCameraServices());
    if (!camera) { return; }

    camera->m_iFOV() = static_cast<std::uint32_t>(fov);
}

bool IsOnGround_LocalPlayer() {
    auto* entity = LocalEntity();
    if (!entity) { return false; }

    // 偏移是各类里的绝对值，直接把 pawn 当 C_BaseEntity 用就行
    return (entity->m_fFlags() & FL_ONGROUND) != 0;
}

IInputState* GetInputState(ICCSGOInput* input) {
    if (!input || !IsUsablePointer(input)) { return nullptr; }

    auto* bytes = reinterpret_cast<unsigned char*>(input);

    const int count = *reinterpret_cast<const int*>(bytes + kInputHistoryCount);
    if (count <= 0 || count > kMaxInputHistory) { return nullptr; }

    void* array = *reinterpret_cast<void**>(bytes + kInputHistoryArray);
    if (!IsUsablePointer(array)) { return nullptr; }

    // 最新一条在末尾，就是这一 tick 的状态
    auto* entry = static_cast<unsigned char*>(array) + kInputHistoryStride * (count - 1);
    return IsUsablePointer(entry) ? reinterpret_cast<IInputState*>(entry) : nullptr;
}

void SetLocalViewAngles(float pitch, float yaw) {
    if (!csClient) { return; }

    auto* view = reinterpret_cast<float*>(csClient + CCSGOInput::kInstance_rva + CCSGOInput::m_angViewAngles);
    if (!IsUsablePointer(view)) { return; }

    view[0] = pitch;
    view[1] = yaw;
}

client::C_BaseEntity* GetLocalPlayer() {
    // 优先用 pawn 全局；某些版本/状态下它是空的，就用 controller 的 m_hPawn 兜底
    if (auto* entity = LocalEntity()) { return entity; }

    if (!csClient) { return nullptr; }

    auto* controller = *reinterpret_cast<client::CCSPlayerController**>(
            csClient + offsets::client::LocalPlayerController);
    if (!controller || reinterpret_cast<uintptr_t>(controller) <= 0x10000) { return nullptr; }

    return reinterpret_cast<client::C_BaseEntity*>(controller->m_hPawn().Get());
}

client::C_BaseEntity* GetPlayerPawn(int slot) {
    if (slot < 1 || slot > kMaxPlayerSlots) { return nullptr; }

    auto* controller = reinterpret_cast<client::CCSPlayerController*>(
            CGameEntitySystem::GetEntityByIndex(slot));
    if (!controller || reinterpret_cast<uintptr_t>(controller) <= 0x10000) { return nullptr; }

    // 只认 T / CT，排除观战位和无效 controller
    const int team = controller->m_iTeamNum();
    if (team != 2 && team != 3) { return nullptr; }

    return reinterpret_cast<client::C_BaseEntity*>(controller->m_hPawn().Get());
}

bool GetEntityOrigin(client::C_BaseEntity* entity, Vec3& out) {
    if (!entity) { return false; }

    auto* node = entity->m_pGameSceneNode();
    if (!node) { return false; }

    const auto origin = node->m_vecAbsOrigin();
    out = { origin.x, origin.y, origin.z };
    return true;
}

int GetEntityTeam(client::C_BaseEntity* entity) {
    if (!entity) { return 0; }
    return entity->m_iTeamNum();
}

bool IsEntityAlive(client::C_BaseEntity* entity) {
    if (!entity) { return false; }
    if (entity->m_iHealth() <= 0) { return false; }
    return entity->m_lifeState() == 0;
}

bool GetLocalViewAngles(float& pitch, float& yaw) {
    if (!csClient) { return false; }

    auto* view = reinterpret_cast<float*>(csClient + CCSGOInput::kInstance_rva + CCSGOInput::m_angViewAngles);
    if (!IsUsablePointer(view)) { return false; }

    pitch = view[0];
    yaw = view[1];
    return true;
}
