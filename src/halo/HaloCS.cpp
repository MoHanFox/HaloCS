//
// Created by MOHAN on 2026/12/5.
//

#include "HaloCS.h"

#include "hook/hooks/player/CreateMoveHook.h"
#include "hook/hooks/player/SerializeHook.h"
#include "hook/hooks/player/WriteSubtickHook.h"
#include "src/halo/api/api.h"
#include "src/halo/hook/hooks/input/RawInputHook.h"
#include "src/halo/hook/hooks/render/PresentHook.h"
#include "src/halo/hook/hooks/render/ViewHook.h"

HMODULE HaloCS::module_ = nullptr;
bool HaloCS::initialized_ = false;
bool HaloCS::unloadRequested_ = false;

static DWORD WINAPI UnloadThread(LPVOID module) {
    Sleep(200);             // 等当前这一帧彻底从 DLL 里退出去
    FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
    return 0;
}

bool HaloCS::Initialize(HMODULE module) {
    module_ = module;

    // 游戏接口没起来（client.dll 还没加载）就没必要留着
    if (!InitApi()) {
        Unload();
        return false;
    }

    // 模块先注册，钩子后装：钩子一装上，渲染线程随时可能回调 OnRender
    Modules().Initialization();

    Hooks().Add<PresentHook>();
    Hooks().Add<RawInputHook>();      // 必须在 PresentHook 之后：MH_Initialize 在它那里做
    Hooks().Add<CreateMoveHook>();
    Hooks().Add<WriteSubtickHook>();  // 静默瞄准在拷入输入历史前写角度
    Hooks().Add<SerializeHook>();     // 静默瞄准在发包前同时改主视角和输入历史
    Hooks().Add<ViewHook>();          // 可选：特征码失效就只是没有第三人称
    //Hooks().Add<UserCmdHook>();
    if (!Hooks().InitializeAll()) {
        Shutdown();
        Unload();
        return false;
    }

    initialized_ = true;
    return true;
}

void HaloCS::Shutdown() {
    Modules().ShutdownAll();
    Hooks().UninstallAll();
    initialized_ = false;
}

void HaloCS::Unload() {
    if (!module_) { return; }
    CreateThread(nullptr, 0, UnloadThread, module_, 0, nullptr);
}

void HaloCS::RequestUnload() {
    unloadRequested_ = true;
}

bool HaloCS::IsUnloadRequested() {
    return unloadRequested_;
}
