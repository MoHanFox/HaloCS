//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_SERIALIZEHOOK_H
#define HALOFORCS2_SERIALIZEHOOK_H

#include "src/halo/hook/IHook.h"

// 钩 SerializeUserCmd：
// 这条命令马上要被序列化发给服务端，本地预测早就跑完了。
// 在这里改视角只影响发出去的字节，镜头和移动不受影响。
class SerializeHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;

        // 拿不到地址也只是少一个分发入口，不该连累别的钩子
        bool IsOptional() const override { return true; }
};

// --- 诊断：move_crc 是不是在序列化内部算的 ---
// 如果在内部算，那我们改完角度的 CRC 是自洽的；
// 如果在外面算，CRC 覆盖的是原始角度，改过的命令会被服务端丢掉。
int SerializeHookCrcCalls();
int SerializeHookCrcInsideSerialize();

// 探针：SerializeMoveCrc 的三个参数里，哪个是我们的命令对象
// 'C' = 就是 CUserCmd 本身，'B' = 是 CBaseUserCmdPB，'-' = 都不是
char SerializeHookCrcArgKind(int index);


#endif //HALOFORCS2_SERIALIZEHOOK_H
