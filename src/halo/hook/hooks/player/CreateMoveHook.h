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
};


#endif //HALOFORCS2_CREATEMOVEHOOK_H
