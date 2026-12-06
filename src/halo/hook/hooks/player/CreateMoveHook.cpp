//
// Created by MOHAN on 2026/12/7.
//

#include "CreateMoveHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"

// 带 CUserCmd 的那个 CreateMove：(CCSGOInput*, slot, CUserCmd*)
using CreateMoveFn = void(__fastcall*)(ICCSGOInput* input, long long slot, ICUserCmd* cmd);

static const char* CREATE_MOVE_SIG = "48 8B C4 4C 89 40 18 48 89 48 08 55 53 57";

static CreateMoveFn original_CreateMove = nullptr;
static void* g_target = nullptr;

static void __fastcall Hooked_CreateMove(ICCSGOInput* input, long long slot, ICUserCmd* cmd) {
    // tick 开始：模块在这里改输入历史（必须在引擎消费之前）
    HaloCS::Modules().OnTick(input, cmd, EventType::PRE);

    original_CreateMove(input, slot, cmd);

    // tick 结束：模块在这里还原、处理非静默
    HaloCS::Modules().OnTick(input, cmd, EventType::POST);
}

bool CreateMoveHook::OnInitialization() {
    const uintptr_t addr = PatternScan("client.dll", CREATE_MOVE_SIG);
    if (!addr) { return false; }

    auto* target = reinterpret_cast<LPVOID>(addr);

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_CreateMove),
                      reinterpret_cast<LPVOID*>(&original_CreateMove)) != MH_OK) {
        return false;
    }

    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        original_CreateMove = nullptr;
        return false;
    }

    g_target = target;
    return true;
}

void CreateMoveHook::OnUninstall() {
    if (g_target) {
        MH_DisableHook(g_target);
        MH_RemoveHook(g_target);
        g_target = nullptr;
    }

    original_CreateMove = nullptr;
}
