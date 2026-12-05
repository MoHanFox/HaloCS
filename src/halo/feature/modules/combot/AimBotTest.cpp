//
// Created by MOHAN on 2026/12/6.
//
#include <imgui.h>
#include <windows.h>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/hook/hooks/player/SerializeHook.h"
#include "src/halo/menu/InputCancel/keybind.h"
#include "src/supports/cs2/include/engine/ccsgoinput.h"

// CCSGOInput 是 client.dll 里内嵌的静态对象，不用解引用
static float* InputViewAngles() {
    static auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleW(L"client.dll"));
    if (!base) { return nullptr; }
    return reinterpret_cast<float*>(base + CCSGOInput::kInstance_rva + CCSGOInput::m_angViewAngles);
}

class AimBotTest : public IModule {
public:
    AimBotTest() : IModule("AimBotTest") {}

    void OnTick(void* input, ICUserCmd* cmd, EventType event) override {
        // 只读当前 tick 的视角，取命令建好的那一份
        if (event != EventType::POST || !cmd) { return; }

        auto* angles = cmd->viewAngles();
        if (!angles) { return; }

        g_AngleX = angles->x;
        g_AngleY = angles->y;
        g_AngleZ = angles->z;

        // 每 tick 都记下真实视角，镜头还原时要用
        realX = angles->x;
        realY = angles->y;
        realZ = angles->z;

        // 第一种思路：在命令里改假角度，让服务端看到
        if (commandYawTest) { angles->y = 90.0f; }
    }

    void OnSerialize(ICUserCmd* cmd) override {
        ++serializeCalls;

        auto* angles = cmd ? cmd->viewAngles() : nullptr;
        if (!angles) { return; }

        lastSentYaw = angles->y;            // 记下真实要发出去的 yaw
        historyCount = cmd->historyCount(); // 这一 tick 的输入历史条数

        if (!silentTest) { return; }

        // 第二种思路：只在序列化期间改
        angles->y = 90.0f;
        cmd->ForEachHistoryAngles([](cmd::QAngle* historyAngles) {
            historyAngles->y = 90.0f;
        });
    }

    void OnRender() override {
        // 把本地镜头掰回真实视角。
        // 引擎在 tick 处理时会把 cmd 的角度同步回 m_angViewAngles，
        // 所以每帧都要盖回去，不然镜头会跟着假角度转。
        if (commandYawTest) {
            if (float* view = InputViewAngles()) {
                view[0] = realX;
                view[1] = realY;
                view[2] = realZ;
            }
        }

        ImGui::Begin("AimBotTest Setting");

        ImGui::Text("Camera: Pitch: %.f ,Yaw: %.f, Roll: %.f", g_AngleX, g_AngleY, g_AngleZ);

        if (float* view = InputViewAngles()) {
            ImGui::Text("Input : Pitch: %.f ,Yaw: %.f", view[0], view[1]);
        }

        ImGui::Separator();
        ImGui::Checkbox("A. Silent yaw (serialize)", &silentTest);
        ImGui::Checkbox("B. Fake yaw in cmd + restore camera", &commandYawTest);

        ImGui::Separator();
        ImGui::Text("Serialize calls: %d", serializeCalls);
        ImGui::Text("History count  : %d", historyCount);
        ImGui::Text("Real sent yaw : %.1f", lastSentYaw);

        ImGui::Separator();
        ImGui::Text("CRC calls   : %d", SerializeHookCrcCalls());
        ImGui::Text("CRC arg1/2/3: %c %c %c",
                    SerializeHookCrcArgKind(0), SerializeHookCrcArgKind(1), SerializeHookCrcArgKind(2));

        ImGui::End();
    }

private:
    float g_AngleX = 0, g_AngleY = 0, g_AngleZ = 0;
    float realX = 0, realY = 0, realZ = 0;
    bool silentTest = false;
    bool commandYawTest = false;
    int serializeCalls = 0;
    int historyCount = 0;
    float lastSentYaw = 0;
};
