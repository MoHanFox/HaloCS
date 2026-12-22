#include <algorithm>
#include <cmath>
#include <imgui.h>

#include "src/halo/api/api.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/utils/math/Math.h"

// 自动压枪：按完整弹道 aim punch 的反方向转动真实视角，按 turnSpeed 限速。
// 不写静默历史，也不做子弹散布补偿。
class AutoRecoil : public IModule {
public:
    AutoRecoil() : IModule("AutoRecoil") {}

    void OnTick(ICCSGOInput*, ICUserCmd*, EventType event) override {
        if (event != EventType::PRE) { return; }

        // 停止开火不能立刻把 applied 清零：真实视角里还留着已经叠加的补偿。
        // 继续跟踪 aim punch 的自然衰减，直到它归零，视角才会平滑回到原位。
        if (!active) { return; }

        auto* local = GetLocalPlayer();
        if (!local || !IsEntityAlive(local)) {
            appliedPitch = 0.0f;
            appliedYaw = 0.0f;
            return;
        }

        Vec3 punch{};
        if (!GetAimPunch(punch)) { return; }

        // 目标补偿是当前 aim punch 的反方向；strength 可以先少压一点。
        const float targetPitch = -punch.x * strength;
        const float targetYaw = -punch.y * strength;

        float deltaPitch = targetPitch - appliedPitch;
        float deltaYaw = YawDelta(appliedYaw, targetYaw);

        // 转角速度限制：两个轴一起按向量长度限速。
        const float distance = std::sqrt(deltaPitch * deltaPitch + deltaYaw * deltaYaw);
        if (distance > turnSpeed && distance > 1.0e-5f) {
            const float scale = turnSpeed / distance;
            deltaPitch *= scale;
            deltaYaw *= scale;
        }

        appliedPitch += deltaPitch;
        appliedYaw = NormalizeYaw(appliedYaw + deltaYaw);

        float pitch = 0.0f;
        float yaw = 0.0f;
        if (!GetLocalViewAngles(pitch, yaw)) { return; }

        pitch = std::clamp(pitch + deltaPitch, -89.0f, 89.0f);
        yaw = NormalizeYaw(yaw + deltaYaw);
        SetLocalViewAngles(pitch, yaw);
    }

    void OnRender() override {
        ImGui::Begin("Auto Recoil");

        ImGui::Checkbox("Enable", &active);
        ImGui::SliderFloat("Turn speed", &turnSpeed, 0.1f, 20.0f, "%.1f deg/tick");
        ImGui::SliderFloat("Strength", &strength, 0.1f, 1.0f, "%.2f");
        ImGui::TextUnformatted("Compensates recoil.");

        ImGui::End();
    }

private:
    bool active = true;
    float turnSpeed = 2.0f;     // 每 tick 最多转动多少度
    float strength = 1.0f;      // 抵消 aim punch 的比例

    // 已经叠加到真实视角上的补偿，用来按速度逐步逼近 target。
    float appliedPitch = 0.0f;
    float appliedYaw = 0.0f;
};
