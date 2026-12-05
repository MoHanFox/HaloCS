#include <imgui.h>

#include "src/halo/api/api.h"
#include "src/halo/HaloCS.h"
#include "src/halo/feature/IModule.h"

// 菜单本身就是一个模块，默认打开，INS 切换显示
class Menu : public IModule {
public:
    Menu() : IModule("Menu") {
        SetKey(VK_INSERT);
    }

    void OnRender() override {
        ImGui::Begin("Halo");

        ImGui::Text("%s  v%s", HaloCS::Name, HaloCS::Version);
        ImGui::Text("User: %s", HaloCS::User);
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

        if (ImGui::Button("Unload DLL")) { HaloCS::RequestUnload(); }

        ImGui::End();
    };
};
