//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_IUSERCMD_H
#define HALOFORCS2_IUSERCMD_H

#include <cstddef>
#include <cstdint>

// 布局来源：src/supports/cs2/include/engine/（CS2 build 14201）
// 游戏更新后偏移会变；下面的 static_assert 会在编译期直接告诉你哪一项对不上了

namespace cmd {

// networkbasetypes.proto CMsgQAngle —— 视角
struct QAngle {
    void* vtable;                // 0x00
    void* metadata;              // 0x08
    std::uint32_t has_bits;      // 0x10  x 0x1, y 0x2, z 0x4
    std::int32_t cached_size;    // 0x14
    float x;                     // 0x18  pitch
    float y;                     // 0x1C  yaw
    float z;                     // 0x20  roll
    std::uint32_t pad;           // 0x24
};
static_assert(offsetof(QAngle, x) == 0x18, "QAngle.x 偏移变了");
static_assert(offsetof(QAngle, y) == 0x1C, "QAngle.y 偏移变了");
static_assert(offsetof(QAngle, z) == 0x20, "QAngle.z 偏移变了");
static_assert(sizeof(QAngle) == 0x28, "QAngle 大小变了");

// usercmd.proto CInButtonStatePB —— 要发给服务端的按键位
struct IButtonStatePB {
    void* vtable;                // 0x00
    void* metadata;              // 0x08
    std::uint32_t has_bits;      // 0x10
    std::int32_t cached_size;    // 0x14
    std::uint64_t held;          // 0x18  buttonstate1：按住
    std::uint64_t changed;       // 0x20  buttonstate2：这一条里变化的
    std::uint64_t scroll;        // 0x28  buttonstate3：滚轮
};
static_assert(offsetof(IButtonStatePB, held) == 0x18, "ButtonStatePB.held 偏移变了");
static_assert(sizeof(IButtonStatePB) == 0x30, "ButtonStatePB 大小变了");

// CUserCmd.m_ButtonState —— 引擎当前的实时按键状态
struct ButtonState {
    void* vtable;                // 0x00（CUserCmd + 0x58）
    std::uint64_t held;          // 0x08（CUserCmd + 0x60）
    std::uint64_t changed;       // 0x10（CUserCmd + 0x68）
    std::uint64_t scroll;        // 0x18（CUserCmd + 0x70）
};
static_assert(offsetof(ButtonState, held) == 0x08, "ButtonState.held 偏移变了");
static_assert(sizeof(ButtonState) == 0x20, "ButtonState 大小变了");

// usercmd.proto CBaseUserCmdPB —— 移动、按键、视角都挂在它下面
struct IBaseUserCmdPB {
    void* vtable;                                // 0x00
    void* metadata;                              // 0x08
    std::uint32_t has_bits;                      // 0x10
    std::int32_t cached_size;                    // 0x14
    void* subtick_arena;                         // 0x18
    std::int32_t subtick_size;                   // 0x20
    std::int32_t subtick_capacity;               // 0x24
    void* subtick_entries;                       // 0x28
    void* move_crc;                              // 0x30  std::string*
    IButtonStatePB* buttons;                      // 0x38
    QAngle* viewangles;                          // 0x40
    void* execution_notes;                       // 0x48
    std::int32_t legacy_command_number;          // 0x50
    std::int32_t client_tick;                    // 0x54
    float forwardmove;                           // 0x58
    float leftmove;                              // 0x5C  注意是 left，不是 side
    float upmove;                                // 0x60
    std::int32_t impulse;                        // 0x64
    std::int32_t weaponselect;                   // 0x68
    std::int32_t random_seed;                    // 0x6C
    std::int32_t mousedx;                        // 0x70
    std::int32_t mousedy;                        // 0x74
    std::uint32_t prediction_offset_ticks_x256;  // 0x78
    std::uint32_t consumed_server_angle_changes; // 0x7C
    std::int32_t cmd_flags;                      // 0x80
    std::uint32_t pawn_entity_handle;            // 0x84
};
static_assert(offsetof(IBaseUserCmdPB, buttons) == 0x38, "BaseUserCmdPB.buttons 偏移变了");
static_assert(offsetof(IBaseUserCmdPB, viewangles) == 0x40, "BaseUserCmdPB.viewangles 偏移变了");
static_assert(offsetof(IBaseUserCmdPB, forwardmove) == 0x58, "BaseUserCmdPB.forwardmove 偏移变了");
static_assert(offsetof(IBaseUserCmdPB, leftmove) == 0x5C, "BaseUserCmdPB.leftmove 偏移变了");
static_assert(sizeof(IBaseUserCmdPB) == 0x88, "BaseUserCmdPB 大小变了");

// cs_usercmd.proto CCSGOUserCmdPB —— 客户端发给服务端的顶层消息
struct CsgoUserCmdPB {
    void* vtable;                              // 0x00
    void* metadata;                            // 0x08
    std::uint32_t has_bits;                    // 0x10  0x1 base
    std::int32_t cached_size;                  // 0x14
    void* history_arena;                       // 0x18
    std::int32_t history_size;                 // 0x20
    std::int32_t history_capacity;             // 0x24
    void* history_entries;                     // 0x28
    IBaseUserCmdPB* base;                       // 0x30  其余字段都在里面
    bool left_hand_desired;                    // 0x38
    bool is_predicting_body_shot_fx;           // 0x39
    bool is_predicting_head_shot_fx;           // 0x3A
    bool is_predicting_kill_ragdolls;          // 0x3B
    std::int32_t attack1_start_history_index;  // 0x3C
    std::int32_t attack2_start_history_index;  // 0x40
    std::uint32_t pad;                         // 0x44
};
static_assert(offsetof(CsgoUserCmdPB, base) == 0x30, "CsgoUserCmdPB.base 偏移变了");
static_assert(sizeof(CsgoUserCmdPB) == 0x48, "CsgoUserCmdPB 大小变了");

// IN_* 按键位（m_nValue / buttonstate1 用的就是这套掩码）
inline constexpr std::uint64_t IN_ATTACK      = 1ull << 0;
inline constexpr std::uint64_t IN_JUMP        = 1ull << 1;
inline constexpr std::uint64_t IN_DUCK        = 1ull << 2;
inline constexpr std::uint64_t IN_FORWARD     = 1ull << 3;
inline constexpr std::uint64_t IN_BACK        = 1ull << 4;
inline constexpr std::uint64_t IN_USE         = 1ull << 5;
inline constexpr std::uint64_t IN_CANCEL      = 1ull << 6;
inline constexpr std::uint64_t IN_LEFT        = 1ull << 7;
inline constexpr std::uint64_t IN_RIGHT       = 1ull << 8;
inline constexpr std::uint64_t IN_MOVELEFT    = 1ull << 9;
inline constexpr std::uint64_t IN_MOVERIGHT   = 1ull << 10;
inline constexpr std::uint64_t IN_ATTACK2     = 1ull << 11;
inline constexpr std::uint64_t IN_RUN         = 1ull << 12;
inline constexpr std::uint64_t IN_RELOAD      = 1ull << 13;
inline constexpr std::uint64_t IN_ALT1        = 1ull << 14;
inline constexpr std::uint64_t IN_ALT2        = 1ull << 15;
inline constexpr std::uint64_t IN_SCORE       = 1ull << 16;
inline constexpr std::uint64_t IN_SPEED       = 1ull << 17;
inline constexpr std::uint64_t IN_WALK        = 1ull << 18;
inline constexpr std::uint64_t IN_ZOOM        = 1ull << 19;
inline constexpr std::uint64_t IN_WEAPON1     = 1ull << 20;
inline constexpr std::uint64_t IN_WEAPON2     = 1ull << 21;
inline constexpr std::uint64_t IN_BULLRUSH    = 1ull << 22;
inline constexpr std::uint64_t IN_GRENADE1    = 1ull << 23;
inline constexpr std::uint64_t IN_GRENADE2    = 1ull << 24;
inline constexpr std::uint64_t IN_ATTACK3     = 1ull << 25;

} // namespace cmd

// CreateMove 的 cmd 参数指向的就是它（CUserCmd，0x98 字节）
struct ICUserCmd {
    void* vtable;                   // 0x00
    std::int64_t commandNumber;     // 0x08
    cmd::CsgoUserCmdPB csgoUserCmd; // 0x10
    cmd::ButtonState buttonState;   // 0x58
    std::uint8_t unknown78[0x1C];   // 0x78  还没定位的 7 个 dword
    std::int32_t subtickState;      // 0x94  == 2 表示引擎在为 subtick 重跑同一条命令

    // 常用
    cmd::IBaseUserCmdPB* base() const { return csgoUserCmd.base; }
    cmd::QAngle* viewAngles() const { return base() ? base()->viewangles : nullptr; }
    cmd::IButtonStatePB* sendButtons() const { return base() ? base()->buttons : nullptr; }
    std::uint64_t heldButtons() const { return buttonState.held; }

    // 这一 tick 的输入历史里有几条记录
    int historyCount() const {
        const int count = csgoUserCmd.history_size;
        if (count <= 0 || count > 128 || !csgoUserCmd.history_entries) { return 0; }
        return count;
    }

    // 第 index 条历史记录里的 view_angles（CCSGOInputHistoryEntryPB + 0x18）
    // 服务端用它做延迟补偿和命中判定，静默瞄准必须连这里一起改。
    cmd::QAngle* historyAngles(int index) const {
        if (index < 0 || index >= historyCount()) { return nullptr; }
        auto** entries = static_cast<void**>(csgoUserCmd.history_entries);
        auto* entry = static_cast<unsigned char*>(entries[index]);
        if (!entry) { return nullptr; }
        return *reinterpret_cast<cmd::QAngle**>(entry + 0x18);
    }

    // 遍历所有历史视角，fn 接收 cmd::QAngle*
    template <class Fn>
    void ForEachHistoryAngles(Fn&& fn) const {
        const int count = historyCount();
        for (int i = 0; i < count; ++i) {
            if (auto* angles = historyAngles(i)) { fn(angles); }
        }
    }
};
static_assert(offsetof(ICUserCmd, commandNumber) == 0x08, "ICUserCmd.commandNumber 偏移变了");
static_assert(offsetof(ICUserCmd, csgoUserCmd) == 0x10, "ICUserCmd.csgoUserCmd 偏移变了");
static_assert(offsetof(ICUserCmd, buttonState) == 0x58, "ICUserCmd.buttonState 偏移变了");
static_assert(offsetof(ICUserCmd, subtickState) == 0x94, "ICUserCmd.subtickState 偏移变了");
static_assert(sizeof(ICUserCmd) == 0x98, "ICUserCmd 大小变了");

// 空结构体：只是类型标签，引擎里对应 CCSGOInput 单例。
// 有它才能让 API 签名自解释，也防止别人随手传个 void* 进来。
struct ICCSGOInput {};

// CreateMove_State / WriteSubtickFromEntry（client.dll + 0xCF7CF0）的第一个参数，
// 按 DWORD 下标排布。函数会把它拷进 CCSGOInputHistoryEntryPB，
// 那份记录就是服务端做延迟补偿和命中判定的依据。
struct IInputState {
    std::uint32_t renderTickCount;      // [0]  → history +0x60
    std::uint32_t renderTickFraction;   // [1]  → history +0x64
    std::uint32_t playerTickCount;      // [2]  → history +0x68
    std::uint32_t playerTickFraction;   // [3]  → history +0x6C

    float pitch;                        // [4]  → history.view_angles.x
    float yaw;                          // [5]  → history.view_angles.y
    float roll;                         // [6]  → history.view_angles.z

    float shootPosX;                    // [7]  → history.shoot_position.x
    float shootPosY;                    // [8]
    float shootPosZ;                    // [9]

    std::uint32_t targetEntityIndex;    // [10] → history +0x74（0xFFFFFFFF 表示没有）

    float targetHeadPosCheck[3];        // [11..13] → history +0x48
    float targetAbsPosCheck[3];         // [14..16] → history +0x50
    float targetAbsAngCheck[3];         // [17..19] → history +0x58

    std::uint32_t frameNumber;          // [20] → history +0x70
};
static_assert(sizeof(IInputState) == 0x54, "IInputState 大小变了");
static_assert(offsetof(IInputState, pitch) == 0x10, "InputState.pitch 不在 +0x10");
static_assert(offsetof(IInputState, shootPosX) == 0x1C, "InputState.shootPosX 偏移变了");
static_assert(offsetof(IInputState, targetEntityIndex) == 0x28, "InputState.targetEntityIndex 偏移变了");
static_assert(offsetof(IInputState, targetHeadPosCheck) == 0x2C, "InputState.targetHeadPosCheck 偏移变了");
static_assert(offsetof(IInputState, frameNumber) == 0x50, "InputState.frameNumber 偏移变了");

#endif //HALOFORCS2_IUSERCMD_H
