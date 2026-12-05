//
// Created by MOHAN on 2026/12/5.
//

#include "SerializeHook.h"

#include <windows.h>
#include <cmath>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"
#include "src/halo/utils/memory/Pointer.h"

// SDK：char __fastcall SerializeUserCmd(double a1, __int64 a2)
//
// 反汇编开头是：
//   8B 4A 20        mov ecx, [rdx+0x20]
//   44 8B 42 30     mov r8d, [rdx+0x30]
// 两个都是 32 位读，正好对上 ICUserCmd 里 csgoUserCmd.has_bits(0x20)
// 和 history_size(0x30)，所以命令指针是第二个参数（rdx），不是第一个。
using SerializeFn = char(__fastcall*)(void* a1, void* cmd);

static constexpr std::ptrdiff_t kSerializeUserCmd_rva = 0x961020;
static const char* SERIALIZE_SIG = "40 55 56 41 57 48 83 EC 60 8B 4A 20 45 33 FF 44 8B 42 30";

static SerializeFn original_Serialize = nullptr;
static void* g_target = nullptr;

// --- move_crc 探针 ---
// CS2 给每条命令算一个 CRC（CBaseUserCmdPB.move_crc，+0x30），
// 服务端拿它校验命令有没有被改过。要是 CRC 覆盖的是原始角度，
// 我们改完的命令就会被丢弃 —— 表现正是"钩子在跑但服务端没反应"。
using SerializeMoveCrcFn = void* (__fastcall*)(void* a1, void* a2, void* a3);

static constexpr std::ptrdiff_t kSerializeMoveCrc_rva = 0x1234090;

static SerializeMoveCrcFn original_SerializeMoveCrc = nullptr;
static void* g_crcTarget = nullptr;

static int g_crcCalls = 0;
static int g_crcInsideSerialize = 0;
static bool g_inSerialize = false;

// 最近一次序列化用的命令对象，用来和 CRC 的参数做比对
static void* g_lastSerializeCmd = nullptr;
static float g_lastPitch = 0.0f;
static float g_lastYaw = 0.0f;
static char g_crcArgKind[3] = { '-', '-', '-' };

int SerializeHookCrcCalls() { return g_crcCalls; }
int SerializeHookCrcInsideSerialize() { return g_crcInsideSerialize; }
char SerializeHookCrcArgKind(int index) {
    if (index < 0 || index > 2) { return '-'; }
    return g_crcArgKind[index];
}

// 按内容认人：CRC 很可能是拿"下一 tick 的命令"算的，和我们记的地址对不上，
// 那就看内存里有没有一组视角和上一 tick 的吻合。
static bool AnglesMatch(const void* angles) {
    if (!IsReadableRange(angles, 0x28)) { return false; }

    const auto* q = static_cast<const cmd::QAngle*>(angles);
    return std::fabs(q->x - g_lastPitch) < 2.0f && std::fabs(q->y - g_lastYaw) < 2.0f;
}

static char DetectKind(void* p) {
    if (!IsReadableRange(p, 0x48)) { return '-'; }

    auto* bytes = static_cast<unsigned char*>(p);

    // ① CUserCmd 或它的拷贝：base 在 +0x40，base 里的 viewangles 在 +0x40
    auto* baseAt40 = *reinterpret_cast<void**>(bytes + 0x40);
    if (IsUsablePointer(baseAt40) && AnglesMatch(static_cast<unsigned char*>(baseAt40) + 0x40)) {
        return 'c';
    }

    // ② CBaseUserCmdPB：viewangles 直接在 +0x40
    if (AnglesMatch(bytes + 0x40)) { return 'b'; }

    // ③ CCSGOUserCmdPB：base 在 +0x30
    auto* baseAt30 = *reinterpret_cast<void**>(bytes + 0x30);
    if (IsUsablePointer(baseAt30) && AnglesMatch(static_cast<unsigned char*>(baseAt30) + 0x40)) {
        return 'm';
    }

    return '-';
}

static void ClassifyCrcArgs(void* a1, void* a2, void* a3) {
    auto* cmd = static_cast<ICUserCmd*>(g_lastSerializeCmd);

    auto* cmdBytes = reinterpret_cast<unsigned char*>(cmd);
    void* msg = IsUsablePointer(cmd) ? static_cast<void*>(cmdBytes + 0x10) : nullptr;
    void* base = IsUsablePointer(cmd) ? static_cast<void*>(cmd->base()) : nullptr;
    void* view = IsUsablePointer(cmd) ? static_cast<void*>(cmd->viewAngles()) : nullptr;

    struct { void* value; int slot; } args[] = { { a1, 0 }, { a2, 1 }, { a3, 2 } };

    for (auto& arg : args) {
        if (!arg.value) { continue; }

        char kind = '-';
        if (arg.value == cmd) { kind = 'C'; }                 // 地址完全一致
        else if (arg.value == msg) { kind = 'M'; }
        else if (base && arg.value == base) { kind = 'B'; }
        else if (view && arg.value == view) { kind = 'V'; }
        else { kind = DetectKind(arg.value); }                // 按内容认

        // 一旦认出过某个参数的身份就记住它，别被后续的 '-' 覆盖
        if (kind != '-' || g_crcArgKind[arg.slot] == '-') {
            g_crcArgKind[arg.slot] = kind;
        }
    }
}

static void* __fastcall Hooked_SerializeMoveCrc(void* a1, void* a2, void* a3) {
    ++g_crcCalls;
    if (g_inSerialize) { ++g_crcInsideSerialize; }

    ClassifyCrcArgs(a1, a2, a3);

    return original_SerializeMoveCrc(a1, a2, a3);
}

// 服务端判定命中用的是输入历史里的视角（CCSGOInputHistoryEntryPB.view_angles），
// 不是 base->viewangles。所以两份都要在序列化期间一起改、一起还原。
struct AngleSnap {
    cmd::QAngle* ptr;
    cmd::QAngle value;
};

static constexpr int kMaxAngleSnaps = 64;

static int CollectAngleSnaps(ICUserCmd* cmd, AngleSnap* snaps) {
    int count = 0;

    auto add = [&](cmd::QAngle* angles) {
        if (!IsUsablePointer(angles) || count >= kMaxAngleSnaps) { return; }
        for (int i = 0; i < count; ++i) {
            if (snaps[i].ptr == angles) { return; }   // 同一个对象只存一次
        }
        snaps[count].ptr = angles;
        snaps[count].value = *angles;
        ++count;
    };

    add(cmd->viewAngles());
    cmd->ForEachHistoryAngles(add);

    return count;
}

static char __fastcall Hooked_Serialize(void* a1, void* cmdPtr) {
    auto* cmd = static_cast<ICUserCmd*>(cmdPtr);

    if (!IsUsablePointer(cmd)) {
        return original_Serialize(a1, cmdPtr);
    }

    AngleSnap snaps[kMaxAngleSnaps];
    const int snapCount = CollectAngleSnaps(cmd, snaps);

    if (snapCount == 0) {
        return original_Serialize(a1, cmdPtr);
    }

    HaloCS::Modules().OnSerialize(cmd);

    g_lastSerializeCmd = cmd;
    if (auto* angles = cmd->viewAngles()) {
        g_lastPitch = angles->x;
        g_lastYaw = angles->y;
    }

    g_inSerialize = true;
    const char result = original_Serialize(a1, cmdPtr);
    g_inSerialize = false;

    // 序列化完立刻还原，本地预测/镜头永远看不到假角度
    for (int i = 0; i < snapCount; ++i) {
        *snaps[i].ptr = snaps[i].value;
    }

    return result;
}

bool SerializeHook::OnInitialization() {
    auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll"));
    if (!base) { return false; }

    // 先按 RVA 取，并校验开头字节；对不上说明游戏更新了，再退回特征码扫描
    auto* candidate = base + kSerializeUserCmd_rva;

    uintptr_t addr = 0;
    if (candidate[0] == 0x40 && candidate[1] == 0x55 && candidate[2] == 0x56 && candidate[3] == 0x41) {
        addr = reinterpret_cast<uintptr_t>(candidate);
    } else {
        addr = PatternScan("client.dll", SERIALIZE_SIG);
    }
    if (!addr) { return false; }

    auto* target = reinterpret_cast<LPVOID>(addr);

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_Serialize),
                      reinterpret_cast<LPVOID*>(&original_Serialize)) != MH_OK) {
        return false;
    }

    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        original_Serialize = nullptr;
        return false;
    }

    g_target = target;

    // 探针装不上不影响主功能
    auto* crcBase = reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll"));
    auto* crcCandidate = crcBase ? crcBase + kSerializeMoveCrc_rva : nullptr;
    if (crcCandidate && crcCandidate[0] == 0x48 && crcCandidate[1] == 0x89 && crcCandidate[2] == 0x5C) {
        auto* crcTarget = reinterpret_cast<LPVOID>(crcCandidate);
        if (MH_CreateHook(crcTarget, reinterpret_cast<LPVOID>(&Hooked_SerializeMoveCrc),
                          reinterpret_cast<LPVOID*>(&original_SerializeMoveCrc)) == MH_OK
            && MH_EnableHook(crcTarget) == MH_OK) {
            g_crcTarget = crcTarget;
        } else {
            MH_RemoveHook(crcTarget);
            original_SerializeMoveCrc = nullptr;
        }
    }

    return true;
}

void SerializeHook::OnUninstall() {
    if (g_target) {
        MH_DisableHook(g_target);
        MH_RemoveHook(g_target);
        g_target = nullptr;
    }

    if (g_crcTarget) {
        MH_DisableHook(g_crcTarget);
        MH_RemoveHook(g_crcTarget);
        g_crcTarget = nullptr;
    }

    original_Serialize = nullptr;
    original_SerializeMoveCrc = nullptr;
}
