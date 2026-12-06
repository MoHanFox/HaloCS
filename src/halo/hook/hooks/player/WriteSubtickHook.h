//
// Created by MOHAN on 2026/12/6.
//

#ifndef HALOFORCS2_WRITESUBTICKHOOK_H
#define HALOFORCS2_WRITESUBTICKHOOK_H

#include "src/halo/hook/IHook.h"

// 钩 WriteSubtickFromEntry（client.dll + 0xCF7CF0）。
//
// 名字来源：cs2-sdk 里叫 WriteSubtickFromEntry，IDA 里叫 CreateMove_State，
// 两者是同一个函数（RVA 一致、原型一致）。CS2 是去符号发布的，
// 这两个名字都是逆向时起的，二进制里并不存在（搜过了，0 次）。
//
// 它把输入状态（InputState*）拷进一条 CCSGOInputHistoryEntryPB，
// 而那份记录是服务端做延迟补偿和命中判定的依据。
// 模块在 OnWriteSubtickFromEntry 里改状态，改完立刻还原。
class WriteSubtickHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;

        bool IsOptional() const override { return true; }
};

#endif //HALOFORCS2_WRITESUBTICKHOOK_H
