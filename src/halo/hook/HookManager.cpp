//
// Created by MOHAN on 2026/12/5.
//

#include "HookManager.h"

bool HookManager::InitializeAll() {
    if (initialized) { return true; }

    for (size_t i = 0; i < hooks.size(); ++i) {
        if (!hooks[i]->OnInitialization()) {
            // 回滚：已经装上的逆序卸掉，别留半截钩子
            for (size_t j = i; j > 0; --j) {
                hooks[j - 1]->OnUninstall();
            }
            return false;
        }
    }

    initialized = true;
    return true;
}

void HookManager::UninstallAll() {
    if (!initialized) { return; }

    // 逆序卸载，和安装顺序相反
    for (size_t i = hooks.size(); i > 0; --i) {
        hooks[i - 1]->OnUninstall();
    }

    initialized = false;
}
