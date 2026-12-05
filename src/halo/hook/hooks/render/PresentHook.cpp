//
// Created by MOHAN on 2026/12/5.
//

#include "PresentHook.h"

#include <windows.h>
#include <d3d11.h>
#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

#include "src/halo/HaloCS.h"

using Present = HRESULT (__stdcall*)(IDXGISwapChain* _this, UINT, UINT);

static Present g_originPresent = nullptr;

static ID3D11Device* g_device = nullptr;
static ID3D11DeviceContext* g_context = nullptr;
static ID3D11RenderTargetView* g_view = nullptr;
static ID3D11Texture2D* g_backBuffer = nullptr;
static HWND g_hwnd = nullptr;
static WNDPROC g_originWndProc = nullptr;
static bool g_initialised = false;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static LRESULT __stdcall WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam)) { return true; }

    // 菜单没吃掉按键才转发给模块；bit30 是按键自动重复，按住不该反复切换
    if (uMsg == WM_KEYDOWN && (lParam & 0x40000000) == 0) {
        HaloCS::Modules().OnKeyDown(static_cast<int>(wParam));
    }

    return CallWindowProc(g_originWndProc, hwnd, uMsg, wParam, lParam);
}

// 后缓冲换了（切分辨率/切全屏）就重建 RTV
static void EnsureView(IDXGISwapChain* swapChain) {
    ID3D11Texture2D* buf = nullptr;
    if (FAILED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&buf))) || !buf) { return; }

    if (buf == g_backBuffer) {
        buf->Release();         // 还是同一张，把多拿的引用还回去
        return;
    }

    if (g_view) { g_view->Release(); g_view = nullptr; }
    if (g_backBuffer) { g_backBuffer->Release(); }
    g_backBuffer = buf;

    if (FAILED(g_device->CreateRenderTargetView(g_backBuffer, nullptr, &g_view))) {
        g_backBuffer->Release();
        g_backBuffer = nullptr;
    }
}

// 第一次 Present 才拿得到游戏的设备和窗口
static bool InitRuntime(IDXGISwapChain* swapChain) {
    if (FAILED(swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_device))) || !g_device) { return false; }
    g_device->GetImmediateContext(&g_context);
    if (!g_context) { return false; }

    DXGI_SWAP_CHAIN_DESC sd{};
    if (FAILED(swapChain->GetDesc(&sd))) { return false; }
    g_hwnd = sd.OutputWindow;

    EnsureView(swapChain);
    if (!g_view) { return false; }

    if (g_hwnd) { g_originWndProc = (WNDPROC)SetWindowLongPtr(g_hwnd, GWLP_WNDPROC, (LONG_PTR)WndProc); }

    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_device, g_context);

    g_initialised = true;
    return true;
}

// 先把这一帧正常呈现出去，再收摊：这时 trampoline 还有效
static void BeginUnload() {
    HaloCS::Shutdown();
    HaloCS::Unload();
}

static HRESULT __stdcall HookedPresent(IDXGISwapChain* _this, UINT a, UINT b) {
    if (!g_originPresent) { return E_FAIL; }

    if (!g_initialised) {
        static int attempts = 0;
        if (!InitRuntime(_this)) {
            // 初始化失败给约 1 秒宽限，别被第一帧的瞬时失败坑了
            if (++attempts <= 60) { return g_originPresent(_this, a, b); }

            auto result = g_originPresent(_this, a, b);
            BeginUnload();
            return result;
        }
    }

    EnsureView(_this);

    if (g_view) {
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // 菜单等模块都在这里画
        HaloCS::Modules().OnRender();

        ImGui::Render();
        g_context->OMSetRenderTargets(1, &g_view, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    }

    // 点了卸载按钮：这一帧照常呈现，然后把钩子和资源摘干净
    if (HaloCS::IsUnloadRequested()) {
        auto result = g_originPresent(_this, a, b);
        BeginUnload();
        return result;
    }

    return g_originPresent(_this, a, b);
}

bool PresentHook::OnInitialization() {
    // 自己建个隐藏窗口来建临时交换链。别用 GetForegroundWindow：
    // 注入时前台窗口可能不属于本进程，独占全屏下也会让创建设备直接失败。
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"HaloForCS2Dummy";
    RegisterClassExW(&wc);

    HWND dummy = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW,
                                 0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);
    if (!dummy) { return false; }

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;   // 缺这个会 E_INVALIDARG
    sd.OutputWindow = dummy;
    sd.SampleDesc.Count = 1;
    sd.Windowed = true;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0 };

    IDXGISwapChain* swapChain = nullptr;
    ID3D11Device* device = nullptr;

    auto hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                            levels, 1, D3D11_SDK_VERSION, &sd,
                                            &swapChain, &device, nullptr, nullptr);

    bool hooked = false;
    if (SUCCEEDED(hr) && swapChain) {
        // 对象指针 -> 虚表指针 -> 虚函数表；父类占了 8 个槽，Present 在第 9 个
        auto vtable = *reinterpret_cast<void***>(swapChain);
        auto present = vtable[8];

        if (present && MH_Initialize() == MH_OK) {
            if (MH_CreateHook(present, reinterpret_cast<void*>(&HookedPresent),
                              reinterpret_cast<LPVOID*>(&g_originPresent)) == MH_OK) {
                hooked = (MH_EnableHook(present) == MH_OK);
                if (!hooked) { MH_RemoveHook(present); }
            }
            if (!hooked) { MH_Uninitialize(); }
        }
    }

    if (device) { device->Release(); }
    if (swapChain) { swapChain->Release(); }
    DestroyWindow(dummy);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return hooked;
}

void PresentHook::OnUninstall() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_RemoveHook(MH_ALL_HOOKS);
    MH_Uninitialize();

    if (IsWindow(g_hwnd) && g_originWndProc) {
        SetWindowLongPtr(g_hwnd, GWLP_WNDPROC, (LONG_PTR)g_originWndProc);
    }
    g_originWndProc = nullptr;
    g_hwnd = nullptr;

    // 没成功初始化过就别碰 ImGui，否则 Debug 下 IM_ASSERT 会直接把游戏断死
    if (g_initialised) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_initialised = false;
    }

    if (g_view) { g_view->Release(); g_view = nullptr; }
    if (g_backBuffer) { g_backBuffer->Release(); g_backBuffer = nullptr; }
    if (g_context) { g_context->Release(); g_context = nullptr; }
    if (g_device) { g_device->Release(); g_device = nullptr; }

    g_originPresent = nullptr;
}
