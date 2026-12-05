//
// Created by MOHAN on 2026/12/5.
//

#include "../keybind.h"

static bool g_capturing = false;
static int g_captured = 0;

void KeyBindBegin() {
    g_capturing = true;
    g_captured = 0;
}

bool KeyBindIsCapturing() {
    return g_capturing;
}

int KeyBindTake() {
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
