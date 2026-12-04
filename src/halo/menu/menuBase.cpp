#include "../../dll_main.h"
#include "../../sdk/offsets.hpp"
#include "../../sdk/client_dll.hpp"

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

    // 测试代码
    // 每帧写一次：client.dll -> dwLocalPlayerPawn -> m_pCameraServices -> m_iFOV
    auto client = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"client.dll"));
    auto pawn = client ? *reinterpret_cast<uintptr_t*>(client + cs2_dumper::offsets::client_dll::dwLocalPlayerPawn) : 0;
    auto camera = pawn ? *reinterpret_cast<uintptr_t*>(pawn + cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_pCameraServices) : 0;
    if (camera) { *reinterpret_cast<int*>(camera + cs2_dumper::schemas::client_dll::CCSPlayerBase_CameraServices::m_iFOV) = g_fov; }

    if (ImGui::Button("Unload DLL")) { unload_requested = true; }
    ImGui::End();

    //ImGui::EndFrame();  Render 会自动结束关键帧
    ImGui::Render();
    //

    g_DeviceContext->OMSetRenderTargets(1, &g_DeviceView, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
