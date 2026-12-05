//
// Created by MOHAN on 2026/12/5.
//

#include "UserCmdHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"
#include "src/halo/utils/memory/Pointer.h"

// SDK：__int64 __fastcall GetCUserCmdBySequenceNumber(__int64 manager, int sequence)
using GetUserCmdFn = void* (__fastcall*)(void* manager, int sequence);

// SDK 写死的 RVA，比特征码稳
static constexpr std::ptrdiff_t kGetUserCmdBySequenceNumber_rva = 0x9447B0;
static const char* GET_USER_CMD_SIG = "40 53 48 83 EC ? 8B DA E8 ? ? ? ? 4C 8B C0";

static GetUserCmdFn original_GetUserCmd = nullptr;
static void* g_target = nullptr;

// 引擎每次取命令都会走这里：拿到的就是它接下来要用的那条。
// 注意同一个 tick 里会被调很多次（历史 / 校验 / 预测都会取），
// 所以模块里对命令的修改必须是幂等的。
static void* __fastcall Hooked_GetUserCmd(void* manager, int sequence) {
    void* cmd = original_GetUserCmd(manager, sequence);

    if (cmd && IsUsablePointer(cmd)) {
        HaloCS::Modules().OnUpdatePCmd(static_cast<ICUserCmd*>(cmd));
    }

    return cmd;
}

bool UserCmdHook::OnInitialization() {
    auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll"));
    if (!base) { return false; }

    // 先按 RVA 取，并校验开头字节；对不上说明游戏更新了，再退回特征码扫描
    auto* candidate = base + kGetUserCmdBySequenceNumber_rva;

    uintptr_t addr = 0;
    if (candidate[0] == 0x40 && candidate[1] == 0x53 && candidate[2] == 0x48 && candidate[3] == 0x83) {
        addr = reinterpret_cast<uintptr_t>(candidate);
    } else {
        addr = PatternScan("client.dll", GET_USER_CMD_SIG);
    }
    if (!addr) { return false; }

    auto* target = reinterpret_cast<LPVOID>(addr);

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_GetUserCmd),
                      reinterpret_cast<LPVOID*>(&original_GetUserCmd)) != MH_OK) {
        return false;
    }

    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        original_GetUserCmd = nullptr;
        return false;
    }

    g_target = target;
    return true;
}

void UserCmdHook::OnUninstall() {
    if (g_target) {
        MH_DisableHook(g_target);
        MH_RemoveHook(g_target);
        g_target = nullptr;
    }

    original_GetUserCmd = nullptr;
}
