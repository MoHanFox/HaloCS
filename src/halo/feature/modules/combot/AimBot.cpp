//
// Created by MOHAN on 2026/12/6.
//
#include <imgui.h>
#include <windows.h>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/menu/InputCancel/keybind.h"
#include "src/halo/utils/math/Math.h"


class AimBotTest : public IModule {
public:
    AimBotTest() : IModule("AimBotTest") {}

    void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) override {
        if (event == EventType::PRE) { ApplyAim(input); return; }

        // POST：先记下这一 tick 的真实视角，再还原改动，最后处理非静默
        if (auto* angles = cmd ? cmd->viewAngles() : nullptr) {
            curPitch = angles->x;
            curYaw = angles->y;
        }

        RestoreInputState();

        if (!silent && wantAim) {
            if (auto* angles = cmd ? cmd->viewAngles() : nullptr) {
                angles->x = aimPitch;
                angles->y = aimYaw;
            }
        }
    }

    void OnRender() override {
        ImGui::Begin("AimBotTest Setting");

        ImGui::Checkbox("Enable", &enabled);
        ImGui::SameLine();
        ImGui::Checkbox("Silent", &silent);

        ImGui::Checkbox("Key trigger", &requireKey);
        ImGui::SameLine();
        ImGui::Checkbox("Fire only", &fireOnly);

        ImGui::SliderFloat("FOV", &fovLimit, 1.0f, 360.0f, "%.0f deg");
        ImGui::SliderFloat("Smooth", &smooth, 0.05f, 1.0f, "%.2f");

        // 不需要按键时，瞄准键没有意义，置灰
        ImGui::BeginDisabled(!requireKey);

        char name[16] = {};
        KeyBindName(aimKey, name, sizeof(name));
        ImGui::Text("Aim key: [%s]", name);
        ImGui::SameLine();
        if (ImGui::Button(KeyBindIsCapturing(this) ? "Press..." : "Bind")) { KeyBindBegin(this); }

        const int captured = KeyBindTake(this);
        if (captured != 0) { aimKey = captured; }

        ImGui::EndDisabled();

        ImGui::End();
    }

private:
    // PRE：这一 tick 的输入历史还没被消费，改它就等于改服务端要看到的角度
    void ApplyAim(ICCSGOInput* input) {
        wantAim = false;

        if (!enabled || !input) { return; }
        if (fireOnly && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) { return; }
        if (requireKey && !(GetAsyncKeyState(aimKey) & 0x8000)) { return; }
        if (!FindTarget()) { return; }

        aimPitch = curPitch + (targetPitch - curPitch) * smooth;
        aimYaw = curYaw + YawDelta(curYaw, targetYaw) * smooth;
        wantAim = true;

        // 静默：把角度写进输入历史，服务端按它判定，本地镜头不动
        if (!silent) { return; }

        if (IInputState* inputHistory = GetInputState(input)) {
            savedEntry = inputHistory;
            savedPitch = inputHistory->pitch;
            savedYaw = inputHistory->yaw;

            inputHistory->pitch = aimPitch;
            inputHistory->yaw = aimYaw;
        }
    }

    void RestoreInputState() {
        if (!savedEntry) { return; }

        savedEntry->pitch = savedPitch;
        savedEntry->yaw = savedYaw;
        savedEntry = nullptr;
    }

    bool FindTarget() {
        auto* local = GetLocalPlayer();
        if (!local) { return false; }

        Vec3 localOrigin{};
        if (!GetEntityOrigin(local, localOrigin)) { return false; }

        const Vec3 eye{ localOrigin.x, localOrigin.y, localOrigin.z + kEyeHeight };
        const int localTeam = GetEntityTeam(local);

        float bestFov = fovLimit;
        bool found = false;

        for (int slot = 1; slot <= kMaxPlayerSlots; ++slot) {
            auto* pawn = GetPlayerPawn(slot);
            if (!pawn || pawn == local) { continue; }
            if (!IsEntityAlive(pawn)) { continue; }
            if (GetEntityTeam(pawn) == localTeam) { continue; }

            Vec3 origin{};
            if (!GetEntityOrigin(pawn, origin)) { continue; }

            const Vec3 point{ origin.x, origin.y, origin.z + kHeadHeight };

            float pitch = 0.0f;
            float yaw = 0.0f;
            AngleTo(eye, point, pitch, yaw);

            const float diff = std::sqrt(YawDelta(curYaw, yaw) * YawDelta(curYaw, yaw)
                                          + (pitch - curPitch) * (pitch - curPitch));
            if (diff >= bestFov) { continue; }

            bestFov = diff;
            targetPitch = pitch;
            targetYaw = yaw;
            found = true;
        }

        return found;
    }

    bool enabled = false;
    bool silent = true;                 // 默认走静默
    bool requireKey = true;             // 是否必须按住瞄准键
    // 默认只在开火那一 tick 改：平时保持真实角度，客户端和服务端不产生分歧
    bool fireOnly = true;
    int aimKey = VK_XBUTTON2;
    float fovLimit = 12.0f;
    float smooth = 0.35f;

    float curPitch = 0.0f;
    float curYaw = 0.0f;

    bool wantAim = false;
    float aimPitch = 0.0f;
    float aimYaw = 0.0f;
    float targetPitch = 0.0f;
    float targetYaw = 0.0f;

    // PRE 改过的那条输入历史，POST 还原（只存 pitch/yaw）
    IInputState* savedEntry = nullptr;
    float savedPitch = 0.0f;
    float savedYaw = 0.0f;
};
