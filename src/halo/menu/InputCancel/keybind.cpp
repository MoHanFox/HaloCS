//
// Created by MOHAN on 2026/12/5.
//

#include "keybind.h"

#include <cstdio>

static const void* g_owner = nullptr;
static bool g_capturing = false;
static int g_captured = 0;

void KeyBindBegin(const void* owner) {
    g_owner = owner;
    g_capturing = true;
    g_captured = 0;
}

bool KeyBindIsCapturing(const void* owner) {
    return g_capturing && g_owner == owner;
}

int KeyBindTake(const void* owner) {
    if (owner != g_owner) { return 0; }

    const int key = g_captured;
    g_captured = 0;
    return key;
}

bool KeyBindHandleMessage(UINT msg, WPARAM wParam) {
    if (!g_capturing) { return false; }
    if (msg != WM_KEYDOWN && msg != WM_SYSKEYDOWN) { return false; }

    const int vk = static_cast<int>(wParam);

    // ESC 取消绑定，别把 ESC 绑上去
    if (vk != VK_ESCAPE) { g_captured = vk; }

    g_capturing = false;
    return true;
}

void KeyBindName(int vk, char* out, size_t size) {
    if (!out || size == 0) { return; }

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
