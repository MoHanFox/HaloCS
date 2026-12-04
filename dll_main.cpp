#include <windows.h>
#include <d3d11.h>
#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <thread>

// Halo
bool initialised = false;

// 挂载 Present
void create();
HRESULT remove(IDXGISwapChain* _this, UINT a, UINT b);
void* orign_present_ptr = nullptr;
using Present = HRESULT (__stdcall*)(IDXGISwapChain* _this, UINT, UINT);
long __stdcall halo_present(IDXGISwapChain* _this, UINT a, UINT b);

// 3D11 for ImGUI
static ID3D11Device* g_Device = nullptr;
static IDXGISwapChain* g_SwapChain = nullptr;
static ID3D11DeviceContext* g_DeviceContext = nullptr;
static ID3D11RenderTargetView* g_DeviceView = nullptr;
static ID3D11Texture2D* g_BackBuffer = nullptr;
static HWND g_HWND = nullptr;

WNDPROC origin_wndProc;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

// DLL 卸载：按钮只置个标志，真正 FreeLibrary 放到独立线程里做，
// 否则在游戏的渲染线程上把自己解映射掉，返回时就踩空了
static HMODULE g_hModule = nullptr;
static bool unload_requested = false;

static DWORD WINAPI UnloadThread(LPVOID) {
    Sleep(200);             // 等当前这一帧彻底从 DLL 里退出去
    FreeLibraryAndExitThread(g_hModule, 0);
    return 0;
}

LRESULT __stdcall WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam)) { return true; }
    return CallWindowProc(origin_wndProc, hwnd, uMsg, wParam, lParam);
}

// Present for halo render
long __stdcall halo_present(IDXGISwapChain* _this, UINT a, UINT b) {
    if (!initialised) {
        if (SUCCEEDED(_this->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_Device))) && g_Device) {
            g_Device->GetImmediateContext(&g_DeviceContext);

            DXGI_SWAP_CHAIN_DESC sd{};
            _this->GetDesc(&sd);
            g_HWND = sd.OutputWindow;

            // 缓冲区：参数要传 &buf，类型必须是 ID3D11Texture2D
            ID3D11Texture2D* buf = nullptr;
            if (SUCCEEDED(_this->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&buf))) && buf) {
                g_Device->CreateRenderTargetView(buf, nullptr, &g_DeviceView);
                g_BackBuffer = buf;         // 引用留着，每帧检查要用它比对
            }

            if (g_DeviceView) {
                if (g_HWND) { origin_wndProc = (WNDPROC)SetWindowLongPtr(g_HWND, GWLP_WNDPROC, (LONG_PTR)WndProc); }

                // 初始化 ImGUI
                ImGui::CreateContext();
                ImGui_ImplWin32_Init(g_HWND);
                ImGui_ImplDX11_Init(g_Device, g_DeviceContext);

                initialised = true;
            }
        }
    }

    // 初始化没成功就直接透传，否则下面会解引用空指针
    if (!initialised) { return ((Present)orign_present_ptr)(_this, a, b); }

    // 切分辨率/切全屏会触发 ResizeBuffers，后缓冲换成新纹理，指针变了就重建 RTV
    ID3D11Texture2D* buf = nullptr;
    if (SUCCEEDED(_this->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&buf))) && buf) {
        if (buf == g_BackBuffer) {
            buf->Release();                 // 还是同一张，把多拿的引用还回去
        } else {
            if (g_DeviceView) { g_DeviceView->Release(); g_DeviceView = nullptr; }
            if (g_BackBuffer) { g_BackBuffer->Release(); }
            g_BackBuffer = buf;
            if (FAILED(g_Device->CreateRenderTargetView(g_BackBuffer, nullptr, &g_DeviceView))) {
                g_BackBuffer->Release();
                g_BackBuffer = nullptr;
            }
        }
    }

    // RTV 没建出来就别往下画
    if (!g_DeviceView) { return ((Present)orign_present_ptr)(_this, a, b); }
    // UI Demo

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();

    ImGui::NewFrame();

    ImGui::Begin("GUI");
    ImGui::Text("Hello, MOHAN. First trying.");
    if (ImGui::Button("Unload DLL")) { unload_requested = true; }
    ImGui::End();

    //ImGui::EndFrame();  Render 会自动结束关键帧
    ImGui::Render();
    //

    g_DeviceContext->OMSetRenderTargets(1, &g_DeviceView, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    // 点了卸载按钮：先把这一帧正常呈现出去（这时 trampoline 还有效），再摘钩、清资源、另起线程卸载
    if (unload_requested) {
        return remove(_this, a, b);
    }

    return ((Present)orign_present_ptr)(_this, a, b);
}

void create() {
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
    if (!dummy) { return; }

    const unsigned level_count = 2;
    D3D_FEATURE_LEVEL levels[level_count] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_11_0,};
    DXGI_SWAP_CHAIN_DESC sd{};

    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;   // 缺这个会 E_INVALIDARG
    sd.OutputWindow = dummy;
    sd.SampleDesc.Count = 1;
    sd.Windowed = true;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    auto hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        levels,
        level_count,
        D3D11_SDK_VERSION,
        &sd,
        &g_SwapChain,       // 指向的是 vtable_ptr
        &g_Device,
        nullptr,
        nullptr
        );

    if (SUCCEEDED(hr) && g_SwapChain) {
        // 对象指针 <- 虚表指针
        auto vtable_ptr = (void***)g_SwapChain;         // 虚表指针
        auto vtable = *vtable_ptr;                // 得到虚函数表
        auto present = vtable[8];                 // 前置接口父类占了虚表的槽位，它在 IDXGISwapChain 是第一位但是父类的方法占了 8 个槽

        if (MH_Initialize() == MH_OK) {
            if (MH_CreateHook(present, reinterpret_cast<void*>(halo_present), &orign_present_ptr) == MH_OK) {
                MH_EnableHook(present);
            }
        }

        g_Device->Release();
        g_SwapChain->Release();
        g_Device = nullptr;         // 这里只是临时设备，别留野指针
        g_SwapChain = nullptr;
    }

    DestroyWindow(dummy);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

HRESULT remove(IDXGISwapChain* _this, UINT a, UINT b) {
    Present original = (Present)orign_present_ptr;
    auto result = original(_this, a, b);

    if (IsWindow(g_HWND) && origin_wndProc) { SetWindowLongPtr(g_HWND, GWLP_WNDPROC, (LONG_PTR)origin_wndProc); }
    MH_DisableHook(MH_ALL_HOOKS);
    MH_RemoveHook(MH_ALL_HOOKS);
    MH_Uninitialize();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    if (g_DeviceView) { g_DeviceView->Release(); g_DeviceView = nullptr; }
    if (g_BackBuffer) { g_BackBuffer->Release(); g_BackBuffer = nullptr; }
    if (g_DeviceContext) { g_DeviceContext->Release(); g_DeviceContext = nullptr; }
    if (g_Device) { g_Device->Release(); g_Device = nullptr; }
    initialised = false;

    CreateThread(nullptr, 0, UnloadThread, nullptr, 0, nullptr);

    return result;
}

struct Thread {
    std::thread thread;
    ~Thread() { if (thread.joinable()) { thread.join(); } }
};

static Thread g_thread;

// DllMain
BOOL __stdcall DllMain(HMODULE hModule,DWORD dwReason,LPVOID lpReserved) {
    if (dwReason == DLL_PROCESS_ATTACH) {
        g_hModule = hModule;
        g_thread.thread = std::move(std::thread(create));
    }
    return TRUE;
}
