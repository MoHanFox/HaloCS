//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_HOOKMANAGER_H
#define HALOFORCS2_HOOKMANAGER_H

#include <cstddef>
#include <vector>

#include "src/halo/hook/IHook.h"

class HookManager {
    public:
        // 单例。故意不在卸载时析构：静态析构会带着加载器锁去碰 MinHook / 图形资源
        static HookManager& Get() {
            static HookManager* instance = new HookManager();
            return *instance;
        }

        // 注册不接管所有权，hook 的生命周期通常和 DLL 一样长
        void Register(IHook* hook) {
            if (!hook) { return; }
            hooks.push_back(hook);
        }

        template <class T>
        T* Add() {
            auto* hook = new T();
            Register(hook);
            return hook;
        }

        // 依次安装；任何一个失败就按逆序回滚已经装上的
        bool InitializeAll();

        // 逆序卸载
        void UninstallAll();

        bool IsInitialized() const { return initialized; }

    private:
        HookManager() = default;

        std::vector<IHook*> hooks;
        // 和 hooks 一一对应：这一项是否真的装上去了
        std::vector<bool> installedHooks;
        bool initialized = false;
};


#endif //HALOFORCS2_HOOKMANAGER_H
