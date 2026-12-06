//
// Created by MOHAN on 2026/12/6.
//
#include <imgui.h>
#include <windows.h>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/utils/math/Math.h"

// 反瞄准：只改输入历史里的角度，也就是服务端做命中判定的那份数据。
// 本地镜头和模型不动（动它们会闪，试过 cmd 角度和骨骼两条路都不行）。
//
// 注册顺序在 AimBot 之前：先让反瞄准写角度，自瞄需要时再覆盖掉。
class AntiAim : public IModule {
public:
    AntiAim() : IModule("AntiAim") {}

    void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) override {
        if (event == EventType::POST) {
            // 记下这一 tick 的真实视角，"背对相机"模式要用
            if (auto* angles = cmd ? cmd->viewAngles() : nullptr) {
                realPitch = angles->x;
                realYaw = angles->y;
            }

            RestoreInputState();
            return;
        }

        // PRE：先还原（正常在上一 tick 的 POST 已经还原过了，这是兜底）
        RestoreInputState();
        hasAntiAngles = false;

        if (!enabled || !input) { return; }

        // 角度先算出来，不依赖输入历史能不能拿到
        if (mode == 0) {
            // 旋转：每 tick 转一个固定角度
            spinYaw = NormalizeYaw(spinYaw + spinSpeed);
            antiYaw = spinYaw;
        } else {
            // 背对相机：真实视角 +180
            antiYaw = NormalizeYaw(realYaw + 180.0f);
        }

        antiPitch = fixedPitch;
        hasAntiAngles = true;

        // 可见模式：直接改本地视角。cmd、模型、相机是同一份数据，
        // 一致所以不会闪 —— 社区里绝大多数"大陀螺"就是这个效果（镜头跟着转）。
        if (visible) {
            SetLocalViewAngles(antiPitch, antiYaw);
        }

        // 输入历史只是"能写就写"，写不上不影响角度本身
        IInputState* inputHistory = GetInputState(input);
        if (!inputHistory) { return; }

        savedEntry = inputHistory;
        savedPitch = inputHistory->pitch;
        savedYaw = inputHistory->yaw;

        inputHistory->pitch = antiPitch;
        inputHistory->yaw = antiYaw;
    }

    void OnRender() override {
        ImGui::Begin("AntiAim Setting");

        ImGui::Checkbox("Enable", &enabled);
        ImGui::SameLine();
        ImGui::Checkbox("Visible", &visible);
        ImGui::Combo("Mode", &mode, "Rotate\0Backward\0");

        if (mode == 0) {
            ImGui::SliderFloat("Spin speed", &spinSpeed, 1.0f, 180.0f, "%.0f deg/tick");
        }

        ImGui::SliderFloat("Pitch", &fixedPitch, -89.0f, 89.0f, "%.0f deg");

        ImGui::End();
    }

private:
    void RestoreInputState() {
        if (!savedEntry) { return; }

        savedEntry->pitch = savedPitch;
        savedEntry->yaw = savedYaw;
        savedEntry = nullptr;
    }

    bool enabled = false;
    // 可见模式：连本地视角一起转（社区主流的"大陀螺"，本地看得见、不闪）
    // 关掉就是静默：只改服务端判定用的输入历史，本地无变化
    bool visible = false;
    int mode = 0;                       // 0 = 旋转, 1 = 背对相机
    float spinSpeed = 60.0f;            // 每 tick 转多少度
    float fixedPitch = 89.0f;           // 反瞄准用的俯仰角

    float spinYaw = 0.0f;               // 旋转模式累加
    float realPitch = 0.0f;             // 真实视角，POST 记录
    float realYaw = 0.0f;
    float antiPitch = 0.0f;             // 当前反瞄准角度
    float antiYaw = 0.0f;
    bool hasAntiAngles = false;

    IInputState* savedEntry = nullptr;
    float savedPitch = 0.0f;
    float savedYaw = 0.0f;
};
