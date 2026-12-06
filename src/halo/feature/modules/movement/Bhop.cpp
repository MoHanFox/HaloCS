#include <imgui.h>
#include <windows.h>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/menu/InputCancel/keybind.h"

// 连跳：按住触发键 + 站在地上 → 给这一帧的命令塞 IN_JUMP
//
// 这里不屏蔽按键，靠"空中清位"制造按下沿：
//   - 在空中：把 IN_JUMP 从命令里清掉
//   - 落地那一下：置上 IN_JUMP
// 引擎看到的是每次落地都有一次新的"按下"，于是自己就连跳了。
class Bhop : public IModule {
public:
    Bhop() : IModule("Bhop") {}

    void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) override {
        // 连跳只改命令里的按键，必须在命令建好之后
        if (event != EventType::POST) { return; }
        if (!cmd) { return; }

        auto* buttons = cmd->sendButtons();

        // 空中：清掉跳跃位。这一步是连跳的关键——
        // 不清的话，引擎会把"一直按着"当成没有新按下，只跳一次。
        if (!IsOnGround_LocalPlayer()) {
            cmd->buttonState.held &= ~cmd::IN_JUMP;
            cmd->buttonState.changed &= ~cmd::IN_JUMP;

            if (buttons) {
                buttons->held &= ~cmd::IN_JUMP;
                buttons->changed &= ~cmd::IN_JUMP;
            }

            jumping = false;
            return;
        }

        // 在地上：按住触发键（或者开了 Force jump）才跳
        if (!forceJump && !(GetAsyncKeyState(triggerKey) & 0x8000)) {
            jumping = false;
            return;
        }

        jumping = true;

        // 引擎的实时状态
        cmd->buttonState.held |= cmd::IN_JUMP;
        cmd->buttonState.changed |= cmd::IN_JUMP;

        // 要发给服务端的 protobuf：held 是"按着"，changed 是"刚按下"这个沿
        if (buttons) {
            buttons->has_bits |= 0x1;
            buttons->held |= cmd::IN_JUMP;
            buttons->changed |= cmd::IN_JUMP;
        }
    }

    void OnRender() override {
        ImGui::Begin("Bhop Setting");

        // 触发键：点 Bind 之后按任意键（ESC 取消）
        const int captured = KeyBindTake(this);
        if (captured != 0) { triggerKey = captured; }

        char name[16] = {};
        KeyBindName(triggerKey, name, sizeof(name));

        ImGui::Text("Trigger : [%s]", name);
        ImGui::SameLine();
        if (ImGui::Button(KeyBindIsCapturing(this) ? "Press..." : "Bind")) { KeyBindBegin(this); }

        ImGui::Checkbox("Force jump (ignore key)", &forceJump);

        ImGui::Separator();
        ImGui::Text("On ground : %s", IsOnGround_LocalPlayer() ? "yes" : "no");
        ImGui::Text("Jumping   : %s", jumping ? "yes" : "no");

        ImGui::End();
    }

private:
    int triggerKey = VK_SPACE;
    bool jumping = false;
    bool forceJump = false;
};
