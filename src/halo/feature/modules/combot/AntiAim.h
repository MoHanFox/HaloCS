//
// 反瞄准（大陀螺 / AA）。CFG 的名字沿用社区叫法，代码里统一按 AA 走。
//

#ifndef HALOFORCS2_ANTIAIM_H
#define HALOFORCS2_ANTIAIM_H

#include <imgui.h>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/utils/math/Math.h"

// 这一 tick 的反瞄准状态。可视化模块只读，不去改任何东西
struct AntiAimSnapshot {
    bool enabled = false;      // 复选框开着
    bool active = false;       // 这一 tick 真的算出了角度
    bool visible = false;      // 可见模式：本地视角跟着转
    int mode = 0;              // 0 = 旋转, 1 = 背对相机
    float realYaw = 0.0f;      // cmd 里的原始视角
    float realPitch = 0.0f;
    float antiYaw = 0.0f;      // 写进输入历史 / 本地视角的角度
    float antiPitch = 0.0f;
    float spinYaw = 0.0f;      // 旋转模式的累加值
};

class AntiAim;

// ModuleManager 建的是唯一实例，可视化模块靠这个拿状态。
// inline：这个头会被多个 TU 包含，变量必须合并成一份
inline AntiAim* g_antiAim = nullptr;

class AntiAim : public IModule {
public:
    AntiAim() : IModule("AntiAim") {
        g_antiAim = this;
    }

    void OnEnable() override {
        UpdateSnapshot();
    }

    // 模块被关掉时把状态收回干净，否则指示器会停在最后一帧的角度上
    void OnDisable() override {
        RestoreInputState();
        hasAntiAngles = false;
        enabled = false;
        UpdateSnapshot();
    }

    void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) override {
        if (event == EventType::POST) {
            RestoreInputState();
            UpdateSnapshot();
            return;
        }

        // PRE：先还原（正常在上一 tick 的 POST 已经还原过了，这是兜底）
        RestoreInputState();

        // 动任何东西之前记下这一 tick 的真实视角。
        // 不能放到 POST：可见模式在下面会把本地视角改成 antiYaw，
        // 引擎随后拿它生成 cmd，POST 读到的 cmd 角度已经是假的了。
        float livePitch = 0.0f;
        float liveYaw = 0.0f;
        if (GetLocalViewAngles(livePitch, liveYaw)) {
            realPitch = livePitch;
            realYaw = liveYaw;
        } else if (auto* angles = cmd ? cmd->viewAngles() : nullptr) {
            realPitch = angles->x;
            realYaw = angles->y;
        }

        hasAntiAngles = false;
        UpdateSnapshot();       // 先把"这一 tick 没有反瞄准"写出去，可视化不会读上一次的残留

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
        if (!inputHistory) {
            UpdateSnapshot();
            return;
        }

        savedEntry = inputHistory;
        savedPitch = inputHistory->pitch;
        savedYaw = inputHistory->yaw;

        inputHistory->pitch = antiPitch;
        inputHistory->yaw = antiYaw;

        UpdateSnapshot();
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

        ImGui::Separator();
        ImGui::Text("real  yaw %7.2f", realYaw);
        ImGui::Text("anti  yaw %7.2f", antiYaw);
        ImGui::Text("delta    %7.2f", YawDelta(realYaw, antiYaw));

        ImGui::End();
    }

    const AntiAimSnapshot& GetSnapshot() const { return snapshot; }

private:
    void UpdateSnapshot() {
        snapshot.enabled = enabled;
        snapshot.active = hasAntiAngles;
        snapshot.visible = visible;
        snapshot.mode = mode;
        snapshot.realYaw = realYaw;
        snapshot.realPitch = realPitch;
        snapshot.antiYaw = antiYaw;
        snapshot.antiPitch = antiPitch;
        snapshot.spinYaw = spinYaw;
    }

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

    AntiAimSnapshot snapshot;
};

inline AntiAim* GetAntiAim() {
    return g_antiAim;
}
#endif //HALOFORCS2_ANTIAIM_H
