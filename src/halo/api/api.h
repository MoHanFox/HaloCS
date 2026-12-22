#pragma once

#include <cstdint>

#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/math/Math.h"

namespace client { class C_BaseEntity; }

// 注入后调用一次：缓存 client.dll 基址、本地玩家指针地址等
bool InitApi();

// 写入视角 FOV
void SetFov(int fov);

// 本地玩家是不是站在地上（m_fFlags 的 FL_ONGROUND 位）
bool IsOnGround_LocalPlayer();

// 取这一 tick 的输入历史（帧历史数组里最新的一条）。
// 它是服务端做延迟补偿和命中判定的来源，改它 = 静默。
// 拿不到返回 nullptr。
IInputState* GetInputState(ICCSGOInput* input);

// 写本地视角（CCSGOInput::m_angViewAngles，+0x688）。
// 改它等于把镜头本身转过去：cmd、模型、相机都会跟着变，一致所以不会闪。
void SetLocalViewAngles(float pitch, float yaw);

// --- 实体 ---

// 玩家槽位数量（controller 实体索引是 1..kMaxPlayerSlots）
inline constexpr int kMaxPlayerSlots = 64;

// 本地玩家 pawn，拿不到返回 nullptr
client::C_BaseEntity* GetLocalPlayer();

// 第 slot 个玩家槽位的 pawn（slot 1..64）。
// 不是真人（观战位/无效 controller）返回 nullptr。
client::C_BaseEntity* GetPlayerPawn(int slot);

// 实体脚底世界坐标
bool GetEntityOrigin(client::C_BaseEntity* entity, Vec3& out);

// 队伍编号（2 = T，3 = CT）
int GetEntityTeam(client::C_BaseEntity* entity);

// 活着的实体（血量 > 0 且 lifeState 为 0）
bool IsEntityAlive(client::C_BaseEntity* entity);

// --- 渲染 ---

// 当前本地视角角度（CCSGOInput::m_angViewAngles）。
// 注意这是引擎里的视角，不是 cmd 里的那份
bool GetLocalViewAngles(float& pitch, float& yaw);

// --- 射击预测 ---

// 当前武器的射击精度状态。GetInaccuracy 本身会按当前速度、离地状态和
// 累计精度惩罚计算，所以移动、跳跃、连发后的状态直接走引擎逻辑。
struct WeaponShotState {
    float inaccuracy = 0.0f;
    float spread = 0.0f;
    float recoilIndex = 0.0f;
    int itemDefinitionIndex = 0;
    int numBullets = 1;
    bool seedSynchronized = false;
};

// 读取并更新当前武器的精度状态
bool GetWeaponShotState(WeaponShotState& out);

// 当前有效 aim punch（已按引擎约定翻倍），供静默角度抵消
bool GetAimPunch(Vec3& out);

// 由“本 tick 会用的视角 + tick”生成服务端散布 seed
bool GetSpreadSeed(const Vec3& angles, int tick, std::uint32_t& outSeed);

// 调引擎 CalculateSpread，返回归一化前的左右/上下偏移量
bool CalculateSpread(std::uint32_t seed, const WeaponShotState& state, float& outX, float& outY);

// 本地玩家 controller 的 m_nTickBase
int GetLocalTickBase();

// 当前武器在这个 tick 是否真的能开火（冷却结束、未换弹、有子弹）
bool IsWeaponReadyToFire(int tick);

// 实体眼睛位置：脚底 + m_vecViewOffset；下蹲/跳跃时比固定眼高准确
bool GetEntityEyePosition(client::C_BaseEntity* entity, Vec3& out);

// 当前 ViewMatrix（16 个 float），供预测射线投影到屏幕
bool GetViewMatrix(float out[16]);
