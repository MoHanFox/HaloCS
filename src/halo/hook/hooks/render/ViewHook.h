//
// Created by MOHAN on 2026/12/7.
//

#ifndef HALOFORCS2_VIEWHOOK_H
#define HALOFORCS2_VIEWHOOK_H

#include "src/halo/hook/IHook.h"

// CViewRender::OverrideView —— 相机算完、还没拿去渲染的那一步。
// 在这里把视点往后拉，就是第三人称；顺便把角度锁回真实视角，
// 这样 AA 转的是模型，不是镜头。
//
// 靠特征码定位，游戏更新后可能失效，所以是可选钩子：装不上就只是没有第三人称。
class ViewHook : public IHook {
public:
    bool OnInitialization() override;
    void OnUninstall() override;
    bool IsOptional() const override { return true; }
};

#endif //HALOFORCS2_VIEWHOOK_H
