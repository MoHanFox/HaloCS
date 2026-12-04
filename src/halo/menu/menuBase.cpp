#include "../../dll_main.h"
#include "../api/api.h"

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

static int g_fov = 90;

// ImGui 渲染部分
void RenderMenu() {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();

    ImGui::NewFrame();

    ImGui::Begin("GUI");
    ImGui::Text("Hello, MOHAN.");

    ImGui::SliderInt("FOV", &g_fov, 60, 160);
    SetFov(g_fov);

    if (ImGui::Button("Unload DLL")) { unload_requested = true; }
    ImGui::End();

    //ImGui::EndFrame();  Render 会自动结束关键帧
    ImGui::Render();
    //

    g_DeviceContext->OMSetRenderTargets(1, &g_DeviceView, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
