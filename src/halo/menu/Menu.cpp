#include <imgui.h>

#include "InputCancel/cursor.h"
#include "InputCancel/keybind.h"
#include "src/halo/HaloCS.h"
#include "src/halo/feature/IModule.h"

// 菜单本身就是一个模块，默认打开，INS 切换显示
class Menu : public IModule {
public:
    Menu() : IModule("Menu") {
        SetKey(VK_INSERT);
    }

    // 打开时接管鼠标（软件光标 + 拦掉游戏的视角输入），关闭时全部还给游戏
    void OnEnable() override { CursorSetMenuOpen(true); }
    void OnDisable() override { CursorSetMenuOpen(false); }

    void OnRender() override {
        ImGui::Begin("Halo");

        ImGui::Text("%s  v%s", HaloCS::Name, HaloCS::Version);
        ImGui::Text("User: %s", HaloCS::User);
        ImGui::Separator();

        // 按键绑定：点 Bind 之后按任意键（ESC 取消）
        const int captured = KeyBindTake(this);
        if (captured != 0) { SetKey(captured); }

        char menuKey[16] = {};
        KeyBindName(GetKey(), menuKey, sizeof(menuKey));
        ImGui::Text("Menu Key: %s", menuKey);
        ImGui::SameLine();
        if (ImGui::Button(KeyBindIsCapturing(this) ? "Press..." : "Bind")) { KeyBindBegin(this); }

        ImGui::Separator();
        // 复选框状态每帧跟模块真实状态同步，别用未初始化的局部变量
        auto* fovModule = HaloCS::Modules().GetModuleByName("Fov");
        bool fovState = fovModule ? fovModule->IsEnabled() : false;
        if (ImGui::Checkbox("Fov", &fovState) && fovModule) {
            fovModule->SetEnabled(fovState);
        }
        ImGui::Separator();
        auto* bhopModule = HaloCS::Modules().GetModuleByName("Bhop");
        bool bhopState = bhopModule ? bhopModule->IsEnabled() : false;
        if (ImGui::Checkbox("Bhop", &bhopState) && bhopModule) {
            bhopModule->SetEnabled(bhopState);
        }
        ImGui::Separator();
        auto* antiAimModule = HaloCS::Modules().GetModuleByName("AntiAim");
        bool antiAimState = antiAimModule ? antiAimModule->IsEnabled() : false;
        if (ImGui::Checkbox("AntiAim", &antiAimState) && antiAimModule) {
            antiAimModule->SetEnabled(antiAimState);
        }
        ImGui::Separator();
        auto* aaVisualModule = HaloCS::Modules().GetModuleByName("AAVisual");
        bool aaVisualState = aaVisualModule ? aaVisualModule->IsEnabled() : false;
        if (ImGui::Checkbox("AA Visual", &aaVisualState) && aaVisualModule) {
            aaVisualModule->SetEnabled(aaVisualState);
        }
        ImGui::Separator();
        auto* aimModule = HaloCS::Modules().GetModuleByName("AimBotTest");
        bool aimState = aimModule ? aimModule->IsEnabled() : false;
        if (ImGui::Checkbox("AimBotTest", &aimState) && aimModule) {
            aimModule->SetEnabled(aimState);
        }
        ImGui::Separator();

        if (ImGui::Button("Unload DLL")) { HaloCS::RequestUnload(); }

        ImGui::End();
    };
};
