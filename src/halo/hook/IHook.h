//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_IHOOK_H
#define HALOFORCS2_IHOOK_H


class IHook {
    public:
    virtual ~IHook() = default;

    // 返回 false 表示这个钩子没装上，HookManager 会回滚已经装好的
    virtual bool OnInitialization() { return true; }
    virtual void OnUninstall() {}
};


#endif //HALOFORCS2_IHOOK_H
