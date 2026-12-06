//
// Created by MOHAN on 2026/12/6.
//

#include "WriteSubtickHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/Pointer.h"

// IDA：CreateMove_State(_DWORD *a1, __int64 a2, char a3, double a4, int a5, __int64 a6)
//
// 参数含义：
//   a1 = InputState*，输入状态（源）
//   a2 = CCSGOInputHistoryEntryPB*，输出（服务端判定依据）
//   a3 = bool，控制要不要写目标校验那几段
//   a4/a5 = 两个浮点时间值，只做 NaN/Inf 检查
//   a6 = 本地玩家 pawn，用它的 +0x330（m_pGameSceneNode）取插值信息
//
// 第 4 个参数在 IDA 里被标成 double（xmm3），原样透传，
// 寄存器里那几个 bit 不变，不影响 a4 实际是 float 还是 double。
using WriteSubtickFn = __int64(__fastcall*)(void* a1, void* a2, char a3, double a4, int a5, void* a6);

static constexpr std::ptrdiff_t kWriteSubtickFromEntry_rva = 0xCF7CF0;

static WriteSubtickFn original_WriteSubtick = nullptr;
static void* g_target = nullptr;

static __int64 __fastcall Hooked_WriteSubtickFromEntry(void* a1, void* a2, char a3, double a4, int a5, void* a6) {
    if (!IsUsablePointer(a1)) {
        return original_WriteSubtick(a1, a2, a3, a4, a5, a6);
    }

    auto* state = static_cast<InputState*>(a1);

    // 存一份原值，调用完整体还原：
    // 引擎只读这份状态，还原不会覆盖它的写入
    const InputState saved = *state;

    HaloCS::Modules().OnWriteSubtickFromEntry(state);

    const __int64 result = original_WriteSubtick(a1, a2, a3, a4, a5, a6);

    *state = saved;

    return result;
}

bool WriteSubtickHook::OnInitialization() {
    auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll"));
    if (!base) { return false; }

    auto* target = base + kWriteSubtickFromEntry_rva;

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_WriteSubtickFromEntry),
                      reinterpret_cast<LPVOID*>(&original_WriteSubtick)) != MH_OK) {
        return false;
    }

    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        original_WriteSubtick = nullptr;
        return false;
    }

    g_target = target;
    return true;
}

void WriteSubtickHook::OnUninstall() {
    if (g_target) {
        MH_DisableHook(g_target);
        MH_RemoveHook(g_target);
        g_target = nullptr;
    }

    original_WriteSubtick = nullptr;
}
