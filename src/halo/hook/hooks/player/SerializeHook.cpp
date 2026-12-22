//
// Created by MOHAN on 2026/12/5.
//

#include "SerializeHook.h"

#include <windows.h>
#include <MinHook.h>

#include "src/halo/HaloCS.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/utils/memory/PatternScan.h"
#include "src/halo/utils/memory/Pointer.h"

using SerializeFn = char(__fastcall*)(void* a1, void* cmd);

static const char* SERIALIZE_USER_CMD_SIG =
        "40 55 56 41 57 48 83 EC 60 8B 4A 20 45 33 FF 44 8B 42 30";

static SerializeFn original_Serialize = nullptr;
static void* g_target = nullptr;

// 服务端结算视角和输入历史都在命令里。序列化前两份都临时替换成静默角度，
// 发送完成后立刻恢复，本地镜头/移动仍然看到真实角度。
struct AngleSnap {
    cmd::QAngle* ptr;
    cmd::QAngle value;
};

static constexpr int kMaxAngleSnaps = 64;

static int CollectAngleSnaps(ICUserCmd* cmd, AngleSnap* snaps) {
    int count = 0;

    auto add = [&](cmd::QAngle* angles) {
        if (!angles || count >= kMaxAngleSnaps) { return; }
        if (!IsReadableRange(angles, sizeof(cmd::QAngle))) { return; }

        for (int i = 0; i < count; ++i) {
            if (snaps[i].ptr == angles) { return; }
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
    if (!cmd || !IsUsablePointer(cmd)) {
        return original_Serialize(a1, cmdPtr);
    }

    AngleSnap snaps[kMaxAngleSnaps];
    const int snapCount = CollectAngleSnaps(cmd, snaps);
    if (snapCount == 0) {
        return original_Serialize(a1, cmdPtr);
    }

    HaloCS::Modules().OnSerialize(cmd);

    const char result = original_Serialize(a1, cmdPtr);

    for (int i = 0; i < snapCount; ++i) {
        *snaps[i].ptr = snaps[i].value;
    }

    return result;
}

bool SerializeHook::OnInitialization() {
    const uintptr_t addr = PatternScan("client.dll", SERIALIZE_USER_CMD_SIG);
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
    return true;
}

void SerializeHook::OnUninstall() {
    if (g_target) {
        MH_DisableHook(g_target);
        MH_RemoveHook(g_target);
        g_target = nullptr;
    }

    original_Serialize = nullptr;
}
