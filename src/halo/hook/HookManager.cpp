//
// Created by MOHAN on 2026/12/5.
//

#include "HookManager.h"

bool HookManager::InitializeAll() {
    if (initialized) { return true; }

    installedHooks.assign(hooks.size(), false);

    for (size_t i = 0; i < hooks.size(); ++i) {
        if (hooks[i]->OnInitialization()) {
            installedHooks[i] = true;
            continue;
        }

        // 可选钩子失败就跳过，别连累其它钩子；
        // 必需钩子失败要把已经装上的逆序回滚，不能留半截
        if (hooks[i]->IsOptional()) { continue; }

        for (size_t j = i; j > 0; --j) {
            if (installedHooks[j - 1]) { hooks[j - 1]->OnUninstall(); }
        }
        return false;
    }

    initialized = true;
    return true;
}

void HookManager::UninstallAll() {
    if (!initialized) { return; }

    // 逆序卸载，和安装顺序相反；没装上的别碰
    for (size_t i = hooks.size(); i > 0; --i) {
        if (installedHooks[i - 1]) { hooks[i - 1]->OnUninstall(); }
    }

    initialized = false;
}
