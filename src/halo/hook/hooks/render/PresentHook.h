//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_PRESENTHOOK_H
#define HALOFORCS2_PRESENTHOOK_H

#include "src/halo/hook/IHook.h"

// IDXGISwapChain::Present 的钩子：安装、渲染、卸载都在这里
class PresentHook : public IHook {
    public:
        bool OnInitialization() override;
        void OnUninstall() override;
};


#endif //HALOFORCS2_PRESENTHOOK_H
