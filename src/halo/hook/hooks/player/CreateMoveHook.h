//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_CREATEMOVEHOOK_H
#define HALOFORCS2_CREATEMOVEHOOK_H
#include "src/halo/hook/IHook.h"

//Overview of CreateMove
//In Counter-Strike 2, CreateMove is responsible for handling all player movement and input-related operations, including:

//Camera rotation (view angles: Pitch, Yaw, Roll)
//Player movement (forward, backward, strafing)
//Action commands (jumping, shooting, crouching)
class CreateMoveHook : public IHook{
public:
    bool OnInitialization() override;
    void OnUninstall() override;

    // 特征码会随游戏更新失效，装不上不该连累其它钩子
    bool IsOptional() const override { return true; }
};


#endif //HALOFORCS2_CREATEMOVEHOOK_H
