//
// Created by MOHAN on 2026/12/5.
//

#include "ModuleManager.h"

#include "src/halo/menu/Menu.cpp"
#include "src/halo/feature/modules/combot/AntiAim.cpp"
#include "src/halo/feature/modules/combot/AimBot.cpp"
#include "src/halo/feature/modules/movement/Bhop.cpp"
#include "src/halo/feature/modules/render/Fov.cpp"
#include "src/halo/feature/modules/render/AAVisual.cpp"

void ModuleManager::Initialization() {
    Add<Menu>()->SetEnabled(true);;
    Add<Bhop>()->SetEnabled(false);;
    Add<Fov>()->SetEnabled(false);;
    // 顺序有意义：AntiAim 在 AimBot 之前，先写反瞄准角度，自瞄需要时再覆盖
    Add<AntiAim>()->SetEnabled(false);
    Add<AimBotTest>()->SetEnabled(false);
    // 反瞄准的本地指示器，默认打开：AA 没开时它什么也不画
    Add<AAVisual>()->SetEnabled(true);
}

void ModuleManager::OnUpdate() {
    for (auto* module : modules) {
        if (module->IsEnabled()) { module->OnUpdate(); }
    }
}

void ModuleManager::OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) {
    if (!cmd) { return; }

    for (auto* module : modules) {
        if (module->IsEnabled()) { module->OnTick(input, cmd, event); }
    }
}

void ModuleManager::OnRender() {
    for (auto* module : modules) {
        if (module->IsEnabled()) { module->OnRender(); }
    }
}

void ModuleManager::OnKeyDown(int key) {
    if (key == 0) { return; }

    for (auto* module : modules) {
        if (module->GetKey() == key) {
            module->SetEnabled(!module->IsEnabled());
        }
    }
}

void ModuleManager::ShutdownAll() {
    for (auto* module : modules) {
        module->SetEnabled(false);
    }
}
