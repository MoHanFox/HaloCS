//
// Silent aim input-history writing.
//

#include "WriteSubtickHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"

using WriteSubtickFromEntryFn = std::int64_t(__fastcall*)(
        IInputState* state, void* entry, char a3, double a4, int a5, void* a6);

static const char* WRITE_SUBTICK_SIG =
        "48 89 5C 24 18 55 57 41 56 48 8D 6C 24 C9 48 81";

static WriteSubtickFromEntryFn original_WriteSubtick = nullptr;
static void* g_target = nullptr;

static std::int64_t __fastcall Hooked_WriteSubtick(
        IInputState* state, void* entry, char a3, double a4, int a5, void* a6) {
    // 没有模块需要写输入历史时直接透传，不碰指针校验。
    if (!HaloCS::Modules().HasWriteSubtickConsumer()) {
        return original_WriteSubtick(state, entry, a3, a4, a5, a6);
    }
    if (!state) {
        return original_WriteSubtick(state, entry, a3, a4, a5, a6);
    }

    const float oldPitch = state->pitch;
    const float oldYaw = state->yaw;
    const float oldRoll = state->roll;

    HaloCS::Modules().OnWriteSubtick(state);

    const std::int64_t result = original_WriteSubtick(state, entry, a3, a4, a5, a6);

    // 引擎已经把状态拷进历史；恢复本地状态，避免下一次 tick 或相机读到假角度。
    state->pitch = oldPitch;
    state->yaw = oldYaw;
    state->roll = oldRoll;
    return result;
}

bool WriteSubtickHook::OnInitialization() {
    const uintptr_t addr = PatternScan("client.dll", WRITE_SUBTICK_SIG);
    if (!addr) { return false; }

    auto* target = reinterpret_cast<LPVOID>(addr);

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_WriteSubtick),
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
