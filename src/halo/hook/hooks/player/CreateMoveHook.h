//
// Created by MOHAN on 2026/12/7.
//

#ifndef HALOFORCS2_CREATEMOVEHOOK_H
#define HALOFORCS2_CREATEMOVEHOOK_H

#include "src/halo/hook/IHook.h"

// 主 tick 钩子：钩"带 CUserCmd 的那个 CreateMove"（client.dll，特征码
// 48 8B C4 4C 89 40 18 48 89 48 08 55 53 57）。
//
// 0xB60580 那个 CreateMove 签名是 (input, slot, bool)，拿不到 cmd；
// 这个函数直接把 CUserCmd 传进来，所以只在它这里分发 OnTick。
class CreateMoveHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;

        bool IsOptional() const override { return true; }
};

#endif //HALOFORCS2_CREATEMOVEHOOK_H
