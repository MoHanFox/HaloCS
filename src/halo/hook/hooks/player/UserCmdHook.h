//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_USERCMDHOOK_H
#define HALOFORCS2_USERCMDHOOK_H

#include "src/halo/hook/IHook.h"

// 钩 GetCUserCmdBySequenceNumber：
// 引擎每次从命令环里取一条 CUserCmd 都会走这个函数，
// 拿到的就是它接下来要用的那条，我们在这里分发给 UpdatePCmd。
class UserCmdHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;

        // 拿不到地址也只是少一个分发入口，不该连累别的钩子
        bool IsOptional() const override { return true; }
};


#endif //HALOFORCS2_USERCMDHOOK_H
