#include "dll_main.h"

#include "halo/HaloCS.h"

#include <windows.h>
#include <cwchar>
#include <thread>

static HMODULE g_hModule = nullptr;
static HANDLE g_instanceMutex = nullptr;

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
        // 同名 mutex 按进程区分：同一进程重复注入不同副本时只让第一份初始化，
        // 避免多套 Present / CreateMove 钩子叠在一起把帧时间拖死。
        wchar_t mutexName[64]{};
        std::swprintf(mutexName, 64, L"Local\\HaloForCS2_%lu",
                      static_cast<unsigned long>(GetCurrentProcessId()));
        g_instanceMutex = CreateMutexW(nullptr, TRUE, mutexName);
        if (g_instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(g_instanceMutex);
            g_instanceMutex = nullptr;
            return TRUE;
        }

        g_hModule = hModule;
        // DllMain 持有加载器锁，建 D3D 设备 / 装钩子交给独立线程
        g_thread.thread = std::move(std::thread(Init));
    } else if (dwReason == DLL_PROCESS_DETACH) {
        if (g_instanceMutex) {
            CloseHandle(g_instanceMutex);
            g_instanceMutex = nullptr;
        }
    }
    return TRUE;
}
