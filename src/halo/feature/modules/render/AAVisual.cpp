//
// AA 的设置面板。
//
// 屏幕上不画任何东西了：罗盘、左下角读数、世界空间射线都删掉了，
// 这里只剩第三人称相机和一行角度读数。
//

#include <imgui.h>

#include "src/halo/feature/IModule.h"
#include "src/halo/feature/ThirdPersonSettings.h"
#include "src/halo/feature/modules/combot/AntiAim.h"
#include "src/halo/menu/InputCancel/cursor.h"
#include "src/halo/utils/math/Math.h"

class AAVisual : public IModule {
public:
    AAVisual() : IModule("AAVisual") {}

    void OnRender() override {
        // 设置窗口跟着菜单走：菜单关掉时屏幕上什么也没有
        if (!CursorIsMenuOpen()) { return; }

        DrawSettings();
    }

private:
    static const AntiAimSnapshot& GetSnapshot() {
        static const AntiAimSnapshot empty{};

        const AntiAim* antiAim = GetAntiAim();
        return antiAim ? antiAim->GetSnapshot() : empty;
    }

    void DrawSettings() const {
        ImGui::SetNextWindowSize(ImVec2(300.0f, 0.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("AA Visual");

        ImGui::TextUnformatted("Third person (ViewHook)");

        ImGui::Checkbox("Enable", &g_thirdPerson.enabled);
        ImGui::SliderFloat("Distance", &g_thirdPerson.distance, 30.0f, 400.0f, "%.0f");
        ImGui::SliderFloat("Height", &g_thirdPerson.height, -80.0f, 120.0f, "%.0f");

        ImGui::Separator();

        const AntiAimSnapshot& local = GetSnapshot();
        if (!local.enabled) {
            ImGui::TextColored(ImVec4(0.65f, 0.65f, 0.65f, 1.0f), "AntiAim 没开");
        } else {
            ImGui::Text("real  %8.2f", local.realYaw);
            ImGui::Text("anti  %8.2f", local.antiYaw);
            ImGui::Text("delta %8.2f", YawDelta(local.realYaw, local.antiYaw));

            // 想看见"自己在转"，模型得跟着 AA 走：AntiAim 的 Visible 要勾上
            if (!local.visible) {
                ImGui::TextColored(ImVec4(0.85f, 0.75f, 0.40f, 1.0f), "勾上 AntiAim 的 Visible，模型才会转");
            }
        }

        ImGui::End();
    }
};
