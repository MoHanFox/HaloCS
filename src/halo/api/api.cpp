#include "api.h"

#include <cmath>
#include <windows.h>

#include "src/halo/utils/memory/PatternScan.h"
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

// 在注入初始化阶段把预测要用的函数地址一次解析完，避免第一次开火才扫描模块。
static void PreResolveShotFunctions();

// 注入后只初始化一次
bool InitApi() {
    csClient = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"client.dll"));
    if (!csClient) { return false; }

    g_localPlayerPawn = reinterpret_cast<uintptr_t*>(csClient + offsets::client::LocalPlayerPawn);
    PreResolveShotFunctions();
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

// ---------------------------------------------------------------------------
// 射击预测
// ---------------------------------------------------------------------------

namespace {

constexpr const char* kGetInaccuracySig =
        "48 89 5C 24 10 55 56 57 48 81 EC B0 00 00 00 44";
constexpr const char* kGetSpreadSig =
        "48 63 91 40 1A 00 00 48 8B 81 88 03 00 00 85 D2 78 10 48 83 FA 02 73 0A "
        "F3 0F 10 84 90 50 07 00";
constexpr const char* kGetAimPunchSig =
        "48 89 5C 24 08 55 56 57 48 8D 6C 24 B9 48 81 EC";
constexpr const char* kComputeRandomSeedSig =
        "48 89 5C 24 08 57 48 81 EC F0 00 00 00 F3 0F 10";
constexpr const char* kCalcSpreadSig =
        "48 8B C4 48 89 58 18 48 89 68 20 89 50 10 56 57";

// m_nSubclassID(0x380) 后面的 vdata 指针；社区验证过的布局。
constexpr std::size_t kWeaponVDataOffset = 0x388;

using GetInaccuracyFn = float(__fastcall*)(void* weapon, float* a, float* b);
using GetSpreadFn = float(__fastcall*)(void* weapon);
using GetAimPunchFn = void(__fastcall*)(void* services, Vec3* out, int slot);
using ComputeRandomSeedFn = std::uint32_t(__fastcall*)(void* a, Vec3* angles, int tick);
using CalcSpreadFn = void(__fastcall*)(
        std::uint16_t itemIndex, int numBullets, int seed2, std::uint32_t seed,
        float inaccuracy, float spread, float recoilIndex, float* outX, float* outY);

template <class T>
T ResolveClientFunction(const char* signature) {
    return reinterpret_cast<T>(PatternScan("client.dll", signature));
}

GetInaccuracyFn GetInaccuracyCall() {
    static const auto fn = ResolveClientFunction<GetInaccuracyFn>(kGetInaccuracySig);
    return fn;
}

GetSpreadFn GetSpreadCall() {
    static const auto fn = ResolveClientFunction<GetSpreadFn>(kGetSpreadSig);
    return fn;
}

GetAimPunchFn GetAimPunchCall() {
    static const auto fn = ResolveClientFunction<GetAimPunchFn>(kGetAimPunchSig);
    return fn;
}

ComputeRandomSeedFn ComputeRandomSeedCall() {
    static const auto fn = ResolveClientFunction<ComputeRandomSeedFn>(kComputeRandomSeedSig);
    return fn;
}

CalcSpreadFn CalcSpreadCall() {
    static const auto fn = ResolveClientFunction<CalcSpreadFn>(kCalcSpreadSig);
    return fn;
}

bool IsFinite(float value) {
    return std::isfinite(value);
}

client::C_CSPlayerPawn* LocalPawnEntity() {
    return reinterpret_cast<client::C_CSPlayerPawn*>(LocalEntity());
}

client::CCSPlayerController* LocalController() {
    if (!csClient) { return nullptr; }

    auto* controller = *reinterpret_cast<client::CCSPlayerController**>(
            csClient + offsets::client::LocalPlayerController);
    if (!controller || !IsUsablePointer(controller)) { return nullptr; }

    return controller;
}

client::C_CSWeaponBase* ActiveWeapon() {
    auto* pawn = LocalPawnEntity();
    if (!pawn) { return nullptr; }

    auto* services = reinterpret_cast<client::C_BasePlayerPawn*>(pawn)->m_pWeaponServices();
    if (!services || !IsUsablePointer(services)) { return nullptr; }

    auto* weapon = services->m_hActiveWeapon().Get();
    if (!weapon || !IsUsablePointer(weapon)) { return nullptr; }

    return reinterpret_cast<client::C_CSWeaponBase*>(weapon);
}

} // namespace

static void PreResolveShotFunctions() {
    (void)GetInaccuracyCall();
    (void)GetSpreadCall();
    (void)GetAimPunchCall();
    (void)ComputeRandomSeedCall();
    (void)CalcSpreadCall();
}

bool GetWeaponShotState(WeaponShotState& out) {
    out = {};

    auto* weapon = ActiveWeapon();
    auto* pawn = LocalPawnEntity();
    auto* controller = LocalController();
    if (!weapon || !pawn || !controller) { return false; }

    auto* weaponBytes = reinterpret_cast<unsigned char*>(weapon);

    // 武器数据（子弹数量）。读不到就按单弹丸处理，武器类型判断仍由 item index 完成任务。
    auto* vdata = *reinterpret_cast<client::CCSWeaponBaseVData**>(weaponBytes + kWeaponVDataOffset);
    if (vdata && IsUsablePointer(vdata)) {
        const int bullets = vdata->m_nNumBullets();
        out.numBullets = bullets > 0 && bullets <= 32 ? bullets : 1;
    }

    // C_CSWeaponBase 的内存布局里包含 C_EconEntity，schema 头文件没有把
    // 这条继承链展开出来，所以这里按同一地址取 item definition。
    auto* econ = reinterpret_cast<client::C_EconEntity*>(weapon);
    out.itemDefinitionIndex = econ->m_AttributeManager().m_Item().m_iItemDefinitionIndex();
    out.recoilIndex = weapon->m_flRecoilIndex();
    out.seedSynchronized = controller->m_bFireBulletsSeedSynchronized();

    if (!IsFinite(out.recoilIndex)) { return false; }

    const auto getInaccuracy = GetInaccuracyCall();
    const auto getSpread = GetSpreadCall();
    if (!getInaccuracy || !getSpread) { return false; }

    // GetInaccuracy 会读取当前速度、离地状态和 m_fAccuracyPenalty；
    // GetSpread 读取当前武器模式与 recoil 状态。两者都不改永久状态。
    const float inaccuracy = getInaccuracy(weapon, nullptr, nullptr);
    const float spread = getSpread(weapon);

    if (!IsFinite(inaccuracy) || inaccuracy < 0.0f) { return false; }
    if (!IsFinite(spread) || spread < 0.0f) { return false; }

    out.inaccuracy = inaccuracy;
    out.spread = spread;
    return true;
}

bool GetAimPunch(Vec3& out) {
    auto* pawn = LocalPawnEntity();
    if (!pawn) { return false; }

    auto* services = pawn->m_pAimPunchServices();
    if (!services || !IsUsablePointer(services)) { return false; }

    const auto getAimPunch = GetAimPunchCall();
    if (!getAimPunch) { return false; }

    Vec3 value{};
    getAimPunch(services, &value, 0);
    if (!IsFinite(value.x) || !IsFinite(value.y) || !IsFinite(value.z)) { return false; }

    out = value;
    return true;
}

bool GetSpreadSeed(const Vec3& angles, int tick, std::uint32_t& outSeed) {
    if (!IsFinite(angles.x) || !IsFinite(angles.y) || !IsFinite(angles.z)) { return false; }

    const auto computeRandomSeed = ComputeRandomSeedCall();
    if (!computeRandomSeed) { return false; }

    Vec3 mutableAngles = angles;
    const std::uint32_t seed = computeRandomSeed(nullptr, &mutableAngles, tick);
    if (seed == 0) { return false; }

    outSeed = seed;
    return true;
}

bool CalculateSpread(std::uint32_t seed, const WeaponShotState& state, float& outX, float& outY) {
    if (seed == 0 || state.itemDefinitionIndex <= 0 || state.numBullets <= 0) { return false; }
    if (!IsFinite(state.inaccuracy) || !IsFinite(state.spread) || !IsFinite(state.recoilIndex)) { return false; }

    const auto calculateSpread = CalcSpreadCall();
    if (!calculateSpread) { return false; }

    float x = 0.0f;
    float y = 0.0f;

    // FireBullets 实际用的是 RandomSeed(seed + 1)，这里保持一致。
    calculateSpread(static_cast<std::uint16_t>(state.itemDefinitionIndex),
                    state.numBullets, 0, seed + 1,
                    state.inaccuracy, state.spread, state.recoilIndex,
                    &x, &y);

    if (!IsFinite(x) || !IsFinite(y)) { return false; }

    outX = x;
    outY = y;
    return true;
}

int GetLocalTickBase() {
    auto* controller = LocalController();
    if (!controller) { return 0; }

    return static_cast<int>(controller->m_nTickBase());
}

bool IsWeaponReadyToFire(int tick) {
    if (tick <= 0) { return false; }

    auto* weapon = ActiveWeapon();
    if (!weapon) { return false; }
    if (weapon->m_bInReload()) { return false; }
    if (weapon->m_iClip1() <= 0) { return false; }

    return weapon->m_nNextPrimaryAttackTick() <= tick;
}

bool GetViewMatrix(float out[16]) {
    if (!csClient || !out) { return false; }

    auto* matrix = reinterpret_cast<const float*>(csClient + offsets::client::ViewMatrix);
    if (!IsReadableRange(matrix, sizeof(float) * 16)) { return false; }

    for (int i = 0; i < 16; ++i) {
        if (!IsFinite(matrix[i])) { return false; }
        out[i] = matrix[i];
    }
    return true;
}

bool GetEntityEyePosition(client::C_BaseEntity* entity, Vec3& out) {
    if (!entity || !IsUsablePointer(entity)) { return false; }

    Vec3 origin{};
    if (!GetEntityOrigin(entity, origin)) { return false; }

    // schema 里 m_vecViewOffset 是服务器网络结构（量化字段），但客户端内存
    // 里实际是 3 个连续 float；社区和本地 dump 都按 Vector 读取。
    constexpr std::ptrdiff_t kViewOffset = 0xF60;
    auto* modelBytes = reinterpret_cast<const unsigned char*>(entity);
    if (!IsReadableRange(modelBytes + kViewOffset, sizeof(float) * 3)) { return false; }

    auto* offset = reinterpret_cast<const float*>(modelBytes + kViewOffset);
    if (!IsFinite(offset[0]) || !IsFinite(offset[1]) || !IsFinite(offset[2])) { return false; }

    out.x = origin.x + offset[0];
    out.y = origin.y + offset[1];
    out.z = origin.z + offset[2];
    return true;
}
