//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_SERIALIZEHOOK_H
#define HALOFORCS2_SERIALIZEHOOK_H

#include "src/halo/hook/IHook.h"

// 钩 SerializeUserCmd：
// 这条命令马上要被序列化发给服务端，本地预测早就跑完了。
// 在这里改命令主视角和历史视角只影响发出去的字节，镜头和移动不受影响。
class SerializeHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;

        // 拿不到地址只是少一个静默写入入口，不该连累别的钩子
        bool IsOptional() const override { return true; }
};

#endif //HALOFORCS2_SERIALIZEHOOK_H
