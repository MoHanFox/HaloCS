#include <imgui.h>
#include <cstdio>

#include "InputCancel/cursor.h"
#include "keybind.h"
#include "src/halo/api/api.h"
#include "src/halo/HaloCS.h"
#include "src/halo/feature/IModule.h"

// 把 VK 码变成看得懂的名字
static void KeyName(int vk, char* out, size_t size) {
    if (vk >= 'A' && vk <= 'Z') { std::snprintf(out, size, "%c", vk); return; }
    if (vk >= '0' && vk <= '9') { std::snprintf(out, size, "%c", vk); return; }

    switch (vk) {
        case VK_INSERT: std::snprintf(out, size, "INS"); return;
        case VK_DELETE: std::snprintf(out, size, "DEL"); return;
        case VK_HOME: std::snprintf(out, size, "HOME"); return;
        case VK_END: std::snprintf(out, size, "END"); return;
        case VK_PRIOR: std::snprintf(out, size, "PGUP"); return;
        case VK_NEXT: std::snprintf(out, size, "PGDN"); return;
        case VK_LSHIFT: std::snprintf(out, size, "LSHIFT"); return;
        case VK_RSHIFT: std::snprintf(out, size, "RSHIFT"); return;
        case VK_LCONTROL: std::snprintf(out, size, "LCTRL"); return;
        case VK_RCONTROL: std::snprintf(out, size, "RCTRL"); return;
        case VK_LMENU: std::snprintf(out, size, "LALT"); return;
        case VK_RMENU: std::snprintf(out, size, "RALT"); return;
        case VK_SPACE: std::snprintf(out, size, "SPACE"); return;
        case VK_TAB: std::snprintf(out, size, "TAB"); return;
        default:
            if (vk >= VK_F1 && vk <= VK_F24) { std::snprintf(out, size, "F%d", vk - VK_F1 + 1); return; }
            std::snprintf(out, size, "0x%02X", vk);
            return;
    }
}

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

        // 开关按键：点 Bind 之后按任意键（ESC 取消）
        const int captured = KeyBindTake();
        if (captured != 0) { SetKey(captured); }

        char name[16] = {};
        KeyName(GetKey(), name, sizeof(name));

        ImGui::Text("Menu Key: %s", name);
        ImGui::SameLine();
        if (ImGui::Button(KeyBindIsCapturing() ? "Press..." : "Bind")) { KeyBindBegin(); }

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
