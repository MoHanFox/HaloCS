//
// Created by MOHAN on 2026/12/7.
//
// 第三人称相机：CViewRender::OverrideView 里把视点沿当前视角反方向后退。
//
// 只动位置，不动角度 —— 相机跟着视角走，AA 怎么转镜头就怎么看。
// CViewSetup 的布局随版本会动，所以写之前先验一遍（有限数、坐标不离谱），
// 最坏情况是相机没效果，不会把游戏搞崩。
//

#include "ViewHook.h"

#include <cmath>
#include <cstddef>

#include <windows.h>
#include <MinHook.h>

#include "src/halo/api/api.h"
#include "src/halo/feature/ThirdPersonSettings.h"
#include "src/halo/utils/math/Math.h"
#include "src/halo/utils/memory/PatternScan.h"

namespace {

// CViewRender::OverrideView(this, CViewSetup*)
using OverrideViewFn = void(__fastcall*)(void* viewRender, void* viewSetup);

constexpr const char* kOverrideViewSignature = "40 53 57 48 83 EC 58 48 8B FA E8 ? ? ? ? 48";

// CViewSetup 里视点位置（和 velocity 的 camera.cpp 一致：0x498 = fov、0x4A0 = origin）
constexpr std::ptrdiff_t kViewOriginOffset = 0x4A0;

OverrideViewFn original_OverrideView = nullptr;
void* g_target = nullptr;

bool ReadableBytes(const void* address, std::size_t bytes) {
    if (!address) { return false; }

    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(address, &info, sizeof(info)) == 0) { return false; }
    if (info.State != MEM_COMMIT) { return false; }
    if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) { return false; }

    const auto start = reinterpret_cast<std::uintptr_t>(address);
    const auto regionEnd = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    return start + bytes <= regionEnd;
}

void ApplyThirdPerson(void* viewSetup) {
    if (!g_thirdPerson.enabled || !viewSetup) { return; }

    auto* base = static_cast<unsigned char*>(viewSetup);
    if (!ReadableBytes(base + kViewOriginOffset, sizeof(float) * 3)) { return; }

    float pitch = 0.0f;
    float yaw = 0.0f;
    if (!GetLocalViewAngles(pitch, yaw)) { return; }
    (void)pitch;

    auto* origin = reinterpret_cast<float*>(base + kViewOriginOffset);
    if (!std::isfinite(origin[0]) || !std::isfinite(origin[1]) || !std::isfinite(origin[2])) { return; }
    if (std::fabs(origin[0]) > 100000.0f || std::fabs(origin[1]) > 100000.0f) { return; }

    // 沿当前视角的反方向退 distance，再按 height 抬降
    const float rad = yaw * kRadPerDeg;

    origin[0] -= std::cos(rad) * g_thirdPerson.distance;
    origin[1] -= std::sin(rad) * g_thirdPerson.distance;
    origin[2] += g_thirdPerson.height;
}

void __fastcall Hooked_OverrideView(void* viewRender, void* viewSetup) {
    if (!original_OverrideView) { return; }

    // 先让游戏自己算完（它会在里面覆盖 setup），我们再改，改的才是最终值
    original_OverrideView(viewRender, viewSetup);

    ApplyThirdPerson(viewSetup);
}

} // namespace

bool ViewHook::OnInitialization() {
    const uintptr_t address = PatternScan("client.dll", kOverrideViewSignature);
    if (!address) { return false; }

    auto* target = reinterpret_cast<LPVOID>(address);

    if (MH_CreateHook(target, reinterpret_cast<LPVOID>(&Hooked_OverrideView),
                      reinterpret_cast<LPVOID*>(&original_OverrideView)) != MH_OK) {
        return false;
    }

    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        original_OverrideView = nullptr;
        return false;
    }

    g_target = target;
    return true;
}

void ViewHook::OnUninstall() {
    if (g_target) {
        MH_DisableHook(g_target);
        MH_RemoveHook(g_target);
        g_target = nullptr;
    }

    original_OverrideView = nullptr;
}
