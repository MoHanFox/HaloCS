//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_RAWINPUT_HOOK_H
#define HALOFORCS2_RAWINPUT_HOOK_H

#include "src/halo/hook/IHook.h"

// Source 2 不走 WM_INPUT，是自己在每帧轮询 raw input 队列。
// 所以只能钩这两个读取入口：拿到位移给自己用，菜单打开时顺手把位移清零，
// 游戏就收不到鼠标移动，视角也就不会转。
class RawInputHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;
};


#endif //HALOFORCS2_RAWINPUT_HOOK_H
