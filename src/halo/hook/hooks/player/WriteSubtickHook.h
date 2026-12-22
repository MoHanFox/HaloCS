//
// Created for silent aim input-history writing.
//

#ifndef HALOFORCS2_WRITESUBTICKHOOK_H
#define HALOFORCS2_WRITESUBTICKHOOK_H

#include "src/halo/hook/IHook.h"

// WriteSubtickFromEntry 会把 IInputState 拷进 CCSGOInputHistoryEntryPB。
// 在调用原函数之前让模块写入静默角度，调用完成后恢复本地状态。
class WriteSubtickHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;

        bool IsOptional() const override { return true; }
};

#endif //HALOFORCS2_WRITESUBTICKHOOK_H
