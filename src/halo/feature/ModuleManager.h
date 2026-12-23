//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_MOUDLEMANAGER_H
#define HALOFORCS2_MOUDLEMANAGER_H

#include <vector>

#include "src/halo/feature/IModule.h"

class ModuleManager {
    public:
    virtual ~ModuleManager() = default;

    // 单例。同样不析构，避免 DLL 卸载时的静态析构顺序问题
    static ModuleManager& Get() {
        static ModuleManager* instance = new ModuleManager();
        return *instance;
    }

    // 具体模块在这里注册，实现放在 feature/modules 下
    void Initialization();

    // 注册不接管所有权
    void Register(IModule* module) {
        if (!module) { return; }
        modules.push_back(module);
    }

    template <class T>
    T* Add() {
        auto* module = new T();
        Register(module);
        return module;
    }

    // 每帧分发
    void OnUpdate();

    // CreateMove 里分发，只给开着的模块。PRE / POST 各分发一次
    void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event);

    // 命令序列化前分发（发包前最后一次改命令的机会）
    void OnSerialize(ICUserCmd* cmd);
    bool HasSerializeConsumer() const;

    // 输入状态写入 CCSGOInputHistoryEntryPB 前分发
    void OnWriteSubtick(IInputState* state);
    bool HasWriteSubtickConsumer() const;

    // 有任何模块开着才需要跑 ImGui 帧
    bool HasAnyEnabled() const;

    // 在 ImGui 帧内分发，只给开着的模块
    void OnRender();

    // 按键切换模块，WndProc 转发进来
    void OnKeyDown(int key);

    // 卸载前把所有还开着的模块关掉
    void ShutdownAll();

    //getModules
    const std::vector<IModule*>& GetModules() const { return modules; }

    // 按名称查找模块，找不到返回 nullptr（不接管所有权）
    IModule* GetModuleByName(const std::string& name) const {
        for (auto* module : modules) {
            if (module && module->GetName() == name) {
                return module;
            }
        }
        return nullptr;
    }

    private:
        //modules
        std::vector<IModule*> modules;
};


#endif //HALOFORCS2_MOUDLEMANAGER_H
