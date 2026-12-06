//
// Created by MOHAN on 2026/12/5.
//

#include "CreateMoveHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"
#include "src/halo/utils/memory/Pointer.h"
#include "src/supports/cs2/include/engine/ccsgoinput.h"
#include "src/supports/cs2/include/offsets/offsets.hpp"

// 真实原型（SDK patterns.json）：
//   void __fastcall CreateMove(_QWORD* a1, int a2, char a3)
//
// 第三个参数是 bool，不是命令指针；命令从引擎的命令环里取。
using CreateMoveFn = void(__fastcall*)(ICCSGOInput* input, int slot, char active);

// CUserCmd 环（SDK cusercmd.h 的注释给的算法）
//   ring = GetUserCmdManager(controller)
//   seq  = *(int*)(ring + 0x5910)
//   cmd  = ring + 0x98 * (seq % 150)
using GetUserCmdManagerFn = void* (__fastcall*)(void* controller);

static constexpr std::ptrdiff_t kGetUserCmdManager_rva = 0x944840;
static constexpr std::ptrdiff_t kCmdRingSequence = 0x5910;
static constexpr std::ptrdiff_t kCmdRingSlotSize = 0x98;
static constexpr int kCmdRingSlots = 150;

static const char* CREATE_MOVE_SIG = "85 D2 0F 85 ? ? ? ? 48 8B C4 44 88 40 18 89";

static CreateMoveFn original_CreateMove = nullptr;
static GetUserCmdManagerFn g_getUserCmdManager = nullptr;
static void* g_createMoveTarget = nullptr;

// 从命令环里取当前这一 tick 的 CUserCmd
// 命令环对同一个 controller 是固定的，GetUserCmdManager 又比较贵，
// 所以缓存一次；controller 变了（换图/重生）再重新解析。
static void* g_cmdRing = nullptr;
static void* g_cmdRingOwner = nullptr;

static ICUserCmd* CurrentUserCmd() {
    auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll"));
    if (!base || !g_getUserCmdManager) { return nullptr; }

    auto* controller = *reinterpret_cast<void**>(base + offsets::client::LocalPlayerController);
    if (!controller) {
        g_cmdRing = nullptr;
        g_cmdRingOwner = nullptr;
        return nullptr;
    }

    if (controller != g_cmdRingOwner) {
        g_cmdRing = g_getUserCmdManager(controller);
        g_cmdRingOwner = controller;
    }

    if (!g_cmdRing) { return nullptr; }

    auto* ringBytes = static_cast<unsigned char*>(g_cmdRing);
    const int sequence = *reinterpret_cast<int*>(ringBytes + kCmdRingSequence);
    if (sequence <= 0) { return nullptr; }

    return reinterpret_cast<ICUserCmd*>(ringBytes + kCmdRingSlotSize * (sequence % kCmdRingSlots));
}

static void __fastcall Hooked_CreateMove(ICCSGOInput* input, int slot, char active) {
    // tick 开始
    ICUserCmd* cmd = CurrentUserCmd();
    HaloCS::Modules().OnTick(input, cmd, EventType::PRE);

    original_CreateMove(input, slot, active);

    // tick 结束
    HaloCS::Modules().OnTick(input, cmd, EventType::POST);
}

// 优先用 SDK 写死的 RVA，顺手校验开头字节；对不上说明游戏更新了，再退回特征码扫描
static uintptr_t FindByRva(const wchar_t* module, std::ptrdiff_t rva, const unsigned char* expect, size_t count) {
    auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleW(module));
    if (!base) { return 0; }

    auto* candidate = base + rva;
    for (size_t i = 0; i < count; ++i) {
        if (candidate[i] != expect[i]) { return 0; }
    }

    return reinterpret_cast<uintptr_t>(candidate);
}

bool CreateMoveHook::OnInitialization() {
    const unsigned char createMoveHead[] = { 0x85, 0xD2, 0x0F, 0x85 };

    uintptr_t createMoveAddr = FindByRva(L"client.dll", CCSGOInput::kCreateMove_rva, createMoveHead, sizeof(createMoveHead));
    if (!createMoveAddr) { createMoveAddr = PatternScan("client.dll", CREATE_MOVE_SIG); }
    if (!createMoveAddr) { return false; }

    g_getUserCmdManager = reinterpret_cast<GetUserCmdManagerFn>(
            reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll")) + kGetUserCmdManager_rva);
    if (!g_getUserCmdManager) { return false; }

    auto* target = reinterpret_cast<LPVOID>(createMoveAddr);

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_CreateMove),
                      reinterpret_cast<LPVOID*>(&original_CreateMove)) != MH_OK) {
        return false;
    }

    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        original_CreateMove = nullptr;
        return false;
    }

    g_createMoveTarget = target;
    return true;
}

void CreateMoveHook::OnUninstall() {
    if (g_createMoveTarget) {
        MH_DisableHook(g_createMoveTarget);
        MH_RemoveHook(g_createMoveTarget);
        g_createMoveTarget = nullptr;
    }

    g_getUserCmdManager = nullptr;
    original_CreateMove = nullptr;
}
