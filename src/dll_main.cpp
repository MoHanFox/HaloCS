#include "dll_main.h"

#include "halo/HaloCS.h"

#include <windows.h>
#include <thread>

static HMODULE g_hModule = nullptr;

// 初始化失败时 haloCS 已经自己收拾干净并卸载了，这里不用再管
void Init() {
    HaloCS::Initialize(g_hModule);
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
        // DllMain 持有加载器锁，建 D3D 设备 / 装钩子交给独立线程
        g_thread.thread = std::move(std::thread(Init));
    }
    return TRUE;
}
