//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_IMODULE_H
#define HALOFORCS2_IMODULE_H
#include <string>
#include <utility>

#include "src/halo/api/interface/Input.h"

enum class EventType {
    PRE,
    POST,
};

class IModule {
    public:
        explicit IModule(std::string name) {
            this->name = std::move(name);
        }

        virtual ~IModule() = default;

        // 分发器
        virtual void OnEnable() {}
        virtual void OnDisable() {}
        // input = CCSGOInput*，cmd = 命令对象
        // PRE 里 cmd 可能还没生成（甚至为空），POST 里一定建好了
        virtual void OnTick(void* input, ICUserCmd* cmd, EventType event) {}
        // 引擎把输入状态写进一条输入历史记录时调用（服务端判定命中的依据）。
        // 改完的 state 只在这一条记录里生效，钩子调用结束会自动还原。
        virtual void OnWriteSubtickFromEntry(InputState* state) {}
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
