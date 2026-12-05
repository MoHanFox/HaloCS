#include <imgui.h>
#include <windows.h>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/menu/InputCancel/cursor.h"
#include "src/halo/menu/InputCancel/keybind.h"

// 连跳：按住触发键 + 站在地上 → 给这一帧的命令塞 IN_JUMP
class Bhop : public IModule {
public:
    Bhop() : IModule("Bhop") {}

    // 连跳开着时，触发键不能给游戏：
    // 游戏收到跳跃键就会自己判定一次跳跃（且只在按下瞬间），
    // 会把我们每 tick 写入的 IN_JUMP 覆盖掉，表现就是只跳一下。
    void OnEnable() override { CursorBlockKey(triggerKey, true); }
    void OnDisable() override { CursorBlockKey(triggerKey, false); }

    void OnMove(void* input, int slot, ICUserCmd* cmd) override {
        jumping = false;

        if (!cmd) { return; }

        const bool keyDown = (GetAsyncKeyState(triggerKey) & 0x8000) != 0;
        if (!keyDown && !forceJump) { return; }

        // 只在地上才跳（空中塞跳跃没意义）
        if (!IsOnGround()) { return; }

        jumping = true;

        // 引擎的实时状态
        cmd->buttonState.held |= cmd::IN_JUMP;
        cmd->buttonState.changed |= cmd::IN_JUMP;

        // 要发给服务端的 protobuf：
        // held 表示"按着"，changed（buttonstate2）才是"刚按下"这个沿，
        // 跳跃判定用的是后者。
        if (auto* buttons = cmd->sendButtons()) {
            buttons->has_bits |= 0x1;
            buttons->held |= cmd::IN_JUMP;
            buttons->changed |= cmd::IN_JUMP;
        }
    }

    void OnRender() override {
        ImGui::Begin("Bhop Setting");

        // 触发键：点 Bind 之后按任意键（ESC 取消）
        const int captured = KeyBindTake(this);
        if (captured != 0) {
            CursorBlockKey(triggerKey, false);      // 旧键放开
            triggerKey = captured;
            if (IsEnabled()) { CursorBlockKey(triggerKey, true); }
        }

        char name[16] = {};
        KeyBindName(triggerKey, name, sizeof(name));

        ImGui::Text("Trigger : [%s]", name);
        ImGui::SameLine();
        if (ImGui::Button(KeyBindIsCapturing(this) ? "Press..." : "Bind")) { KeyBindBegin(this); }

        ImGui::Checkbox("Force jump (ignore key)", &forceJump);

        ImGui::Separator();
        ImGui::Text("On ground : %s", IsOnGround() ? "yes" : "no");
        ImGui::Text("Jumping   : %s", jumping ? "yes" : "no");

        ImGui::End();
    }

private:
    int triggerKey = VK_SPACE;
    bool jumping = false;
    bool forceJump = false;
};
