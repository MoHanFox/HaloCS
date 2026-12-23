//
// Created by MOHAN on 2026/12/5.
//

#include "RawInputHook.h"

#include <windows.h>
#include <MinHook.h>

#include "../../../menu/InputCancel/cursor.h"

using GetRawInputBufferFn = UINT (WINAPI*)(PRAWINPUT pData, PUINT pcbSize, UINT cbSizeHeader);
using GetRawInputDataFn = UINT (WINAPI*)(HRAWINPUT hRawInput, UINT uiCommand, LPVOID pData, PUINT pcbSize, UINT cbSizeHeader);

static GetRawInputBufferFn g_originGetRawInputBuffer = nullptr;
static GetRawInputDataFn g_originGetRawInputData = nullptr;

// 处理一条鼠标输入：位移和按键都喂给光标，菜单开着时再从游戏那份数据里清掉。
// 光清位移只能冻结视角，按键还在游戏手里，左键照样开火。
static void ProcessMouse(RAWINPUT* raw) {
    if (!raw || raw->header.dwType != RIM_TYPEMOUSE) { return; }

    const RAWMOUSE mouse = raw->data.mouse;     // 先拷一份，后面要清零

    if (!(mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
        CursorOnRawDelta(mouse.lLastX, mouse.lLastY);
    }

    if (mouse.usButtonFlags & RI_MOUSE_WHEEL) {
        CursorOnRawWheel(static_cast<short>(mouse.usButtonData));
    }

    CursorOnRawButtons(mouse.usButtonFlags);

    if (!CursorIsMenuOpen()) { return; }

    raw->data.mouse.lLastX = 0;
    raw->data.mouse.lLastY = 0;
    raw->data.mouse.usButtonFlags = 0;
    raw->data.mouse.usButtonData = 0;
}

static UINT WINAPI HookedGetRawInputBuffer(PRAWINPUT pData, PUINT pcbSize, UINT cbSizeHeader) {
    const UINT result = g_originGetRawInputBuffer(pData, pcbSize, cbSizeHeader);

    // 菜单关闭时输入原样交给游戏，不需要遍历/改写 RAWINPUT。
    if (!CursorIsMenuOpen()) { return result; }
    if (result == 0 || result == static_cast<UINT>(-1) || !pData || !pcbSize || *pcbSize == 0) { return result; }

    BYTE* cur = reinterpret_cast<BYTE*>(pData);
    BYTE* end = cur + *pcbSize;

    // 一块内存里可能连着好几条 RAWINPUT，靠 header.dwSize 往后走
    while (cur + sizeof(RAWINPUTHEADER) <= end) {
        auto* raw = reinterpret_cast<RAWINPUT*>(cur);
        if (raw->header.dwSize == 0 || cur + raw->header.dwSize > end) { break; }

        ProcessMouse(raw);

        cur += raw->header.dwSize;
    }

    return result;
}

static UINT WINAPI HookedGetRawInputData(HRAWINPUT hRawInput, UINT uiCommand, LPVOID pData, PUINT pcbSize, UINT cbSizeHeader) {
    const UINT result = g_originGetRawInputData(hRawInput, uiCommand, pData, pcbSize, cbSizeHeader);

    if (!CursorIsMenuOpen()) { return result; }
    if (result == static_cast<UINT>(-1) || !pData || uiCommand != RID_INPUT) { return result; }

    ProcessMouse(reinterpret_cast<RAWINPUT*>(pData));

    return result;
}

bool RawInputHook::OnInitialization() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) { return false; }

    auto buffer = reinterpret_cast<LPVOID>(GetProcAddress(user32, "GetRawInputBuffer"));
    auto data = reinterpret_cast<LPVOID>(GetProcAddress(user32, "GetRawInputData"));
    if (!buffer || !data) { return false; }

    if (MH_CreateHook(buffer, reinterpret_cast<void*>(&HookedGetRawInputBuffer),
                      reinterpret_cast<LPVOID*>(&g_originGetRawInputBuffer)) != MH_OK) {
        return false;
    }

    if (MH_CreateHook(data, reinterpret_cast<void*>(&HookedGetRawInputData),
                      reinterpret_cast<LPVOID*>(&g_originGetRawInputData)) != MH_OK) {
        MH_RemoveHook(buffer);
        return false;
    }

    if (MH_EnableHook(buffer) != MH_OK || MH_EnableHook(data) != MH_OK) {
        MH_DisableHook(buffer);
        MH_DisableHook(data);
        MH_RemoveHook(buffer);
        MH_RemoveHook(data);
        return false;
    }

    return true;
}

void RawInputHook::OnUninstall() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        auto buffer = reinterpret_cast<LPVOID>(GetProcAddress(user32, "GetRawInputBuffer"));
        auto data = reinterpret_cast<LPVOID>(GetProcAddress(user32, "GetRawInputData"));

        if (buffer) { MH_DisableHook(buffer); MH_RemoveHook(buffer); }
        if (data) { MH_DisableHook(data); MH_RemoveHook(data); }
    }

    g_originGetRawInputBuffer = nullptr;
    g_originGetRawInputData = nullptr;
}
