//
// Created by MOHAN on 2026/12/5.
//

#include "CreateMoveHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"
#include "src/supports/cs2/include/engine/ccsgoinput.h"

// 真实原型（SDK patterns.json）：
//   void __fastcall CreateMove(_QWORD* a1, int a2, char a3)
//
// 第三个参数是 bool：x64 下只保证低 8 位有效，高 56 位是垃圾，
// 所以绝不能当指针用。命令对象在函数内部才拿得到，只能另找入口。
using CreateMoveFn = void(__fastcall*)(void* input, int slot, char active);

// 命令来源：引擎内部用 GetCUserCmdBySequenceNumber 取当前 tick 的 CUserCmd
using GetUserCmdFn = void* (__fastcall*)(void* manager, int sequence);

static const char* CREATE_MOVE_SIG = "85 D2 0F 85 ? ? ? ? 48 8B C4 44 88 40 18 89";
static const char* GET_USER_CMD_SIG = "40 53 48 83 EC ? 8B DA E8 ? ? ? ? 4C 8B C0";

// SDK 写死的 RVA，比特征码稳
static constexpr std::ptrdiff_t kGetUserCmdBySequenceNumber_rva = 0x9447B0;

static CreateMoveFn original_CreateMove = nullptr;
static GetUserCmdFn original_GetUserCmd = nullptr;

static void* g_createMoveTarget = nullptr;
static void* g_getUserCmdTarget = nullptr;

// 参数里的指针先验一遍再用：非空、8 字节对齐、且这段内存真的可读。
// 拿到的不是合法指针时顶多不生效，不会崩游戏。
//
// 这个函数一秒会被调用上万次（引擎一个 tick 要取十来次命令），
// 所以缓存上一次校验通过的指针，别每次都走 VirtualQuery。
static bool IsUsablePointer(const void* p) {
    static const void* lastOk = nullptr;
    if (p == lastOk) { return true; }

    const auto value = reinterpret_cast<uintptr_t>(p);
    if (value == 0 || (value & 0x7) != 0) { return false; }

    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(p, &info, sizeof(info)) == 0) { return false; }
    if (info.State != MEM_COMMIT) { return false; }
    if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) { return false; }

    lastOk = p;
    return true;
}

// 引擎每次要取命令都会走这里。
// 命令是在 CreateMove 内部才被取出来的，所以必须在这里改：
// 在 CreateMove 入口改的话，拿到的是上一 tick 的命令，早就发出去了。
static void* __fastcall Hooked_GetUserCmd(void* manager, int sequence) {
    void* cmd = original_GetUserCmd(manager, sequence);

    if (cmd && IsUsablePointer(cmd)) {
        // 这里拿不到 CCSGOInput，input 给 nullptr，slot 用序列号凑合
        HaloCS::Modules().OnMove(nullptr, sequence, static_cast<ICUserCmd*>(cmd));
    }

    return cmd;
}

static void __fastcall Hooked_CreateMove(void* input, int slot, char active) {
    original_CreateMove(input, slot, active);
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
    const unsigned char getUserCmdHead[] = { 0x40, 0x53, 0x48, 0x83 };

    uintptr_t createMoveAddr = FindByRva(L"client.dll", CCSGOInput::kCreateMove_rva, createMoveHead, sizeof(createMoveHead));
    if (!createMoveAddr) { createMoveAddr = PatternScan("client.dll", CREATE_MOVE_SIG); }
    if (!createMoveAddr) { return false; }

    uintptr_t getUserCmdAddr = FindByRva(L"client.dll", kGetUserCmdBySequenceNumber_rva, getUserCmdHead, sizeof(getUserCmdHead));
    if (!getUserCmdAddr) { getUserCmdAddr = PatternScan("client.dll", GET_USER_CMD_SIG); }
    if (!getUserCmdAddr) { return false; }

    auto* createMove = reinterpret_cast<LPVOID>(createMoveAddr);
    auto* getUserCmd = reinterpret_cast<LPVOID>(getUserCmdAddr);

    if (MH_CreateHook(createMove, reinterpret_cast<LPVOID>(&Hooked_CreateMove),
                      reinterpret_cast<LPVOID*>(&original_CreateMove)) != MH_OK) {
        return false;
    }

    if (MH_CreateHook(getUserCmd, reinterpret_cast<LPVOID>(&Hooked_GetUserCmd),
                      reinterpret_cast<LPVOID*>(&original_GetUserCmd)) != MH_OK) {
        MH_RemoveHook(createMove);
        return false;
    }

    if (MH_EnableHook(createMove) != MH_OK || MH_EnableHook(getUserCmd) != MH_OK) {
        MH_DisableHook(createMove);
        MH_DisableHook(getUserCmd);
        MH_RemoveHook(createMove);
        MH_RemoveHook(getUserCmd);
        original_CreateMove = nullptr;
        original_GetUserCmd = nullptr;
        return false;
    }

    g_createMoveTarget = createMove;
    g_getUserCmdTarget = getUserCmd;
    return true;
}

void CreateMoveHook::OnUninstall() {
    if (g_createMoveTarget) {
        MH_DisableHook(g_createMoveTarget);
        MH_RemoveHook(g_createMoveTarget);
        g_createMoveTarget = nullptr;
    }

    if (g_getUserCmdTarget) {
        MH_DisableHook(g_getUserCmdTarget);
        MH_RemoveHook(g_getUserCmdTarget);
        g_getUserCmdTarget = nullptr;
    }

    original_CreateMove = nullptr;
    original_GetUserCmd = nullptr;
}
