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
#include <cstdio>
#include <cstdarg>

#include "src/halo/HaloCS.h"
#include "../../../menu/InputCancel/cursor.h"
#include "src/halo/menu/keybind.h"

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

static LRESULT __stdcall WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

// --- 临时诊断：定位"消息进不进得来"，定位完就删 ---
static int g_diagInput = 0;
static int g_diagMove = 0;
static int g_diagOurProc = 0;

static void DiagLog(const char* fmt, ...) {
    char path[MAX_PATH] = {};
    DWORD len = GetTempPathA(MAX_PATH, path);
    if (len == 0 || len >= MAX_PATH) { return; }
    std::snprintf(path + len, MAX_PATH - len, "HaloCursor.log");

    std::FILE* file = std::fopen(path, "a");
    if (!file) { return; }
    std::va_list args;
    va_start(args, fmt);
    std::vfprintf(file, fmt, args);
    va_end(args);
    std::fputc('\n', file);
    std::fclose(file);
}

// 游戏自己可能会把窗口过程装回去（SDL 重建窗口之类），发现不是我们的就重新挂
static void EnsureWndProc() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) { GetWindowThreadProcessId(fg, &pid); }
    if (!fg || pid != GetCurrentProcessId()) { return; }

    if (GetWindowLongPtr(fg, GWLP_WNDPROC) != reinterpret_cast<LONG_PTR>(WndProc)) {
        g_originWndProc = (WNDPROC)SetWindowLongPtr(fg, GWLP_WNDPROC, (LONG_PTR)WndProc);
        g_hwnd = fg;
        CursorSetWindow(fg);
        DiagLog("resubclass fg=%p", static_cast<void*>(fg));
    }
    g_diagOurProc = (GetWindowLongPtr(fg, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(WndProc));
}

static LRESULT __stdcall WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    // 上下文还没建好的时候别碰 ImGui，直接透传
    if (!ImGui::GetCurrentContext()) {
        return CallWindowProc(g_originWndProc, hwnd, uMsg, wParam, lParam);
    }

    // 原始鼠标位移：菜单开着时只给我们用，不传给游戏，镜头就不会跟着转
    if (uMsg == WM_INPUT) {
        ++g_diagInput;
        CursorOnRawInput(lParam);
        if (CursorIsMenuOpen()) { return 0; }
        return CallWindowProc(g_originWndProc, hwnd, uMsg, wParam, lParam);
    }

    // 系统光标被游戏每帧拉回中心，别让它覆盖虚拟光标的位置
    if (uMsg == WM_MOUSEMOVE) {
        ++g_diagMove;
        CursorOnMouseMove(lParam);      // 收不到 WM_INPUT 的游戏靠这个兜底
        if (CursorIsMenuOpen()) { return 0; }
        return CallWindowProc(g_originWndProc, hwnd, uMsg, wParam, lParam);
    }

    // 绑键捕获：这一次按键只给绑定用，热键和游戏都拿不到
    if (KeyBindHandleMessage(uMsg, wParam)) { return true; }

    // ImGui 先吃一遍：菜单里的点击、滚轮、键盘输入要能生效
    if (ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam)) { return true; }

    // 模块的开关按键（INS）要能穿过拦截，所以先分发再判断要不要拦
    // bit30 是按键自动重复；文本框有焦点时不分发，否则打字会误触热键
    if ((uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN) && (lParam & 0x40000000) == 0
        && !ImGui::GetIO().WantTextInput) {
        HaloCS::Modules().OnKeyDown(static_cast<int>(wParam));
    }

    // 菜单开着时，鼠标和键盘都不外溢到游戏（不然会开枪、会走动）
    if (CursorShouldBlockMessage(uMsg)) { return true; }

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

    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // 光标完全由我们自己管：系统光标不碰，菜单打开时画软件箭头
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_device, g_context);

    // 上下文建好之后再挂窗口过程，否则这期间进来的消息会拿着空上下文进 WndProc
    if (g_hwnd) { g_originWndProc = (WNDPROC)SetWindowLongPtr(g_hwnd, GWLP_WNDPROC, (LONG_PTR)WndProc); }
    CursorSetWindow(g_hwnd);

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

    // 窗口过程被游戏装回去了就重新挂，不然输入全进游戏，我们的菜单收不到鼠标
    EnsureWndProc();

    static int diagFrames = 0;
    if (++diagFrames >= 120) {
        diagFrames = 0;

        float vx = 0.0f;
        float vy = 0.0f;
        CursorGetPos(&vx, &vy);

        CURSORINFO ci{};
        ci.cbSize = sizeof(ci);
        GetCursorInfo(&ci);

        POINT p{};
        GetCursorPos(&p);

        int rawBuffer = 0;
        int rawData = 0;
        CursorTakeRawCounters(&rawBuffer, &rawData);

        DiagLog("tick menu=%d ours=%d in=%d move=%d show=%d pos=%ld,%ld virt=%.0f,%.0f raw=%d buf=%d data=%d",
                CursorIsMenuOpen() ? 1 : 0, g_diagOurProc, g_diagInput, g_diagMove,
                (ci.flags & CURSOR_SHOWING) ? 1 : 0, static_cast<long>(p.x), static_cast<long>(p.y),
                vx, vy, CursorRawSeen() ? 1 : 0, rawBuffer, rawData);

        g_diagInput = 0;
        g_diagMove = 0;
    }

    if (g_view) {
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();

        // 必须在后端 NewFrame 之后：它可能用系统坐标兜底，这里压过它
        CursorUpdate();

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
