//
// Created by MOHAN on 2026/12/5.
//

#include "ModuleManager.h"

#include "src/halo/menu/Menu.cpp"
#include "src/halo/feature/modules/combot/AimBotTest.cpp"
#include "src/halo/feature/modules/movement/Bhop.cpp"
#include "src/halo/feature/modules/render/Fov.cpp"

void ModuleManager::Initialization() {
    Add<Menu>()->SetEnabled(true);;
    Add<Bhop>()->SetEnabled(false);;
    Add<Fov>()->SetEnabled(false);;
    Add<AimBotTest>()->SetEnabled(false);
}

void ModuleManager::OnUpdate() {
    for (auto* module : modules) {
        if (module->IsEnabled()) { module->OnUpdate(); }
    }
}

void ModuleManager::OnTick(void* input, ICUserCmd* cmd, EventType event) {
    if (!cmd) { return; }

    for (auto* module : modules) {
        if (module->IsEnabled()) { module->OnTick(input, cmd, event); }
    }
}

void ModuleManager::OnWriteSubtickFromEntry(InputState* state) {
    if (!state) { return; }

    for (auto* module : modules) {
        if (module->IsEnabled()) { module->OnWriteSubtickFromEntry(state); }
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
