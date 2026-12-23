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
        virtual void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) {}
        // 命令即将序列化发给服务端时调用（本地预测已结束）。
        // 在这里改视角只影响发出去的字节，镜头和移动不受影响。
        virtual void OnSerialize(ICUserCmd* cmd) {}
        // WriteSubtickFromEntry 把 IInputState 拷进输入历史之前调用。
        virtual void OnWriteSubtick(IInputState* state) { (void)state; }

        // 只有真正需要改发包/输入历史的模块才返回 true；
        // 钩子先问这一句，没人用就完全跳过快照和内存校验。
        virtual bool NeedsSerialize() const { return false; }
        virtual bool NeedsWriteSubtick() const { return false; }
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
