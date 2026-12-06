//
// Created by MOHAN on 2026/12/6.
//
#include <imgui.h>
#include <windows.h>

#include <cmath>

#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/menu/InputCancel/keybind.h"
#include "src/supports/cs2/include/impl/entity_system.hpp"
#include "src/supports/cs2/include/offsets/offsets.hpp"

namespace {

constexpr float kDegPerRad = 57.2957795f;
constexpr float kEyeHeight = 64.0f;     // 眼睛高度（相对脚底），够用了
constexpr float kHeadHeight = 66.0f;    // 目标点：大致头部高度

struct Vec3 {
    float x, y, z;
};

client::C_BaseEntity* LocalPawn() {
    auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"client.dll"));
    if (!base) { return nullptr; }

    return *reinterpret_cast<client::C_BaseEntity**>(base + offsets::client::LocalPlayerPawn);
}

bool OriginOf(client::C_BaseEntity* ent, Vec3& out) {
    if (!ent) { return false; }

    auto* node = ent->m_pGameSceneNode();
    if (!node) { return false; }

    const auto origin = node->m_vecAbsOrigin();
    out = { origin.x, origin.y, origin.z };
    return true;
}

// 这一 tick 是不是在开火：看命令里的 IN_ATTACK
bool IsFiring(ICUserCmd* cmd) {
    if (!cmd) { return false; }

    if (cmd->buttonState.held & cmd::IN_ATTACK) { return true; }

    if (auto* buttons = cmd->sendButtons()) {
        return (buttons->held & cmd::IN_ATTACK) != 0;
    }

    return false;
}

// 把 yaw 差折算到 [-180, 180]，否则从 179 到 -179 会转一大圈
float YawDelta(float from, float to) {
    float delta = to - from;
    while (delta > 180.0f) { delta -= 360.0f; }
    while (delta < -180.0f) { delta += 360.0f; }
    return delta;
}

// 眼睛 -> 目标 的角度（Source 约定：pitch 向下为正，yaw 逆时针为正）
void AngleTo(const Vec3& eye, const Vec3& target, float& pitch, float& yaw) {
    const float dx = target.x - eye.x;
    const float dy = target.y - eye.y;
    const float dz = target.z - eye.z;

    const float horizontal = std::sqrt(dx * dx + dy * dy);

    pitch = -std::atan2(dz, horizontal) * kDegPerRad;
    yaw = std::atan2(dy, dx) * kDegPerRad;
}

} // namespace


class AimBotTest : public IModule {
public:
    AimBotTest() : IModule("AimBotTest") {}

    void OnTick(void* input, ICUserCmd* cmd, EventType event) override {
        if (event != EventType::POST) { return; }

        wantAim = false;

        auto* angles = cmd ? cmd->viewAngles() : nullptr;
        if (!angles) { return; }

        curPitch = angles->x;
        curYaw = angles->y;

        if (!enabled) { return; }

        // 只在开火那一 tick 转向
        if (fireOnly && !IsFiring(cmd)) { return; }

        // 需要按键触发时，按住瞄准键才生效；关掉就是常开
        if (requireKey && !(GetAsyncKeyState(aimKey) & 0x8000)) { return; }

        if (!FindTarget()) { return; }

        const float pitch = curPitch + (targetPitch - curPitch) * smooth;
        const float yaw = curYaw + YawDelta(curYaw, targetYaw) * smooth;

        // 非静默：直接改命令，镜头会跟着转
        if (!silent) {
            angles->x = pitch;
            angles->y = yaw;
            return;
        }

        // 静默：等引擎写输入历史时再塞，镜头不动
        aimPitch = pitch;
        aimYaw = yaw;
        wantAim = true;
    }

    // 引擎把输入状态写进历史记录时调用（服务端判定命中的依据）。
    // 改这里的角度只影响那一条记录，本地视角和预测都不动。
    void OnWriteSubtickFromEntry(InputState* state) override {
        if (!wantAim || !state) { return; }

        state->pitch = aimPitch;
        state->yaw = aimYaw;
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
    bool FindTarget() {
        auto* local = LocalPawn();
        if (!local) { return false; }

        Vec3 localOrigin;
        if (!OriginOf(local, localOrigin)) { return false; }

        const Vec3 eye{ localOrigin.x, localOrigin.y, localOrigin.z + kEyeHeight };
        const int localTeam = local->m_iTeamNum();

        float bestFov = fovLimit;
        bool found = false;

        for (int i = 1; i <= 64; ++i) {
            auto* controller = reinterpret_cast<client::CCSPlayerController*>(
                    CGameEntitySystem::GetEntityByIndex(i));
            if (!controller || reinterpret_cast<uintptr_t>(controller) <= 0x10000) { continue; }

            const int team = controller->m_iTeamNum();
            if (team != 2 && team != 3) { continue; }

            auto* pawn = reinterpret_cast<client::C_BaseEntity*>(controller->m_hPawn().Get());
            if (!pawn || pawn == local) { continue; }
            if (pawn->m_iHealth() <= 0) { continue; }
            if (pawn->m_lifeState() != 0) { continue; }
            if (pawn->m_iTeamNum() == localTeam) { continue; }

            Vec3 origin;
            if (!OriginOf(pawn, origin)) { continue; }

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
    bool fireOnly = false;              // 是否只在开火时转向
    int aimKey = VK_XBUTTON2;
    float fovLimit = 12.0f;
    float smooth = 0.35f;

    float curPitch = 0.0f;
    float curYaw = 0.0f;

    float targetPitch = 0.0f;
    float targetYaw = 0.0f;

    bool wantAim = false;
    float aimPitch = 0.0f;
    float aimYaw = 0.0f;
};
