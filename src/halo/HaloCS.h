//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_HALOCS_H
#define HALOFORCS2_HALOCS_H

#include <windows.h>

#include "src/halo/feature/ModuleManager.h"
#include "src/halo/hook/HookManager.h"

// 统一入口：外挂信息 + 各 Manager 的调度
class HaloCS {
    public:
        // 外挂信息
        static constexpr const char* Name = "HaloCS";
        static constexpr const char* Version = "0.1.0";
        static constexpr const char* User = "MOHAN";

        // 注入后调一次。任何一步失败都会自己收拾干净并把 DLL 卸掉
        static bool Initialize(HMODULE module);

        // 收摊：关模块、卸钩子（钩子自己负责 ImGui / 图形资源 / 窗口过程）
        static void Shutdown();

        // 起线程把 DLL 从进程里卸掉
        static void Unload();

        // 菜单点卸载时置标志，渲染线程下一帧处理
        static void RequestUnload();
        static bool IsUnloadRequested();

        // 统一调度
        static HookManager& Hooks() { return HookManager::Get(); }
        static ModuleManager& Modules() { return ModuleManager::Get(); }

    private:
        static HMODULE module_;
        static bool initialized_;
        static bool unloadRequested_;
};


#endif //HALOFORCS2_HALOCS_H
