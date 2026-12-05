//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_IMODULE_H
#define HALOFORCS2_IMODULE_H
#include <string>
#include <utility>

#include "src/halo/api/interface/Input.h"


class IModule {
    public:
        explicit IModule(std::string name) {
            this->name = std::move(name);
        }

        virtual ~IModule() = default;

        // 分发器
        virtual void OnEnable() {}
        virtual void OnDisable() {}
        // input = CCSGOInput*，slot = 分槽索引，cmd = 当前 tick 的命令
        virtual void OnMove(void* input, int slot, ICUserCmd* cmd) {}
        virtual void OnUpdate() {}
        // 在 ImGui 的 NewFrame 和 Render 之间调用
        virtual void OnRender() {}

        const std::string& GetName() const { return name; }
        int GetKey() const { return key; }
        void SetKey(int key) { this->key = key; }
        bool IsEnabled() const { return enabled; }

        // 由 ModuleManager 调用，切换状态的同时回调 OnEnable / OnDisable
        void SetEnabled(bool value) {
            if (enabled == value) { return; }
            enabled = value;
            if (enabled) { OnEnable(); } else { OnDisable(); }
        }

    private:
        std::string name;
        int key = 0;
        bool enabled = false;
};


#endif //HALOFORCS2_IMODULE_H
