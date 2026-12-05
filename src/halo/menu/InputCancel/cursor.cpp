//
// Created by MOHAN on 2026/12/5.
//

#include "cursor.h"

#include <windowsx.h>
#include <imgui.h>
#include <atomic>

static HWND g_hwnd = nullptr;

static bool g_menuOpen = false;
static bool g_needCenter = false;

// 被功能模块占用的按键：游戏不该再看到它们
static bool g_blockedKeys[256] = {};
static int g_blockedKeyCount = 0;

void CursorBlockKey(int vk, bool blocked) {
    if (vk <= 0 || vk >= 256) { return; }
    if (g_blockedKeys[vk] == blocked) { return; }

    g_blockedKeys[vk] = blocked;
    g_blockedKeyCount += blocked ? 1 : -1;
}

bool CursorIsKeyBlocked(int vk) {
    if (vk <= 0 || vk >= 256) { return false; }
    return g_blockedKeys[vk];
}

bool CursorShouldSwallowRawInput(LPARAM lParam) {
    // 没有按键被占用时直接跳过，别为每条 WM_INPUT 都去解析 raw input
    if (g_blockedKeyCount == 0) { return false; }

    RAWINPUT raw{};
    UINT size = sizeof(raw);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1)) { return false; }
    if (raw.header.dwType != RIM_TYPEKEYBOARD) { return false; }

    // VKey 为 0xFF 表示无效/伪造的按键，不用管
    if (raw.data.keyboard.VKey == 0xFF) { return false; }

    return CursorIsKeyBlocked(raw.data.keyboard.VKey);
}

static float g_x = 0.0f;
static float g_y = 0.0f;

// 有的游戏用 warp 方式接管鼠标（每帧把光标拉回窗口中心），根本收不到 WM_INPUT。
// 这种情况下只能从 WM_MOUSEMOVE 里"从中心出发"的那一段还原真实位移。
static bool g_rawSeen = false;
static bool g_afterWarp = true;
static POINT g_lastPos{};

// raw input 钩子里（可能是游戏的输入线程）写，渲染线程读
static std::atomic<bool> g_pendingButtons[5];
static std::atomic<float> g_pendingWheel{ 0.0f };
static bool g_appliedButtons[5] = {};

void CursorSetWindow(HWND hwnd) {
    g_hwnd = hwnd;
}

void CursorSetMenuOpen(bool open) {
    if (g_menuOpen == open) { return; }

    g_menuOpen = open;
    g_needCenter = open;    // 打开时回到屏幕中心，别从上次的位置飘过来
    g_afterWarp = true;

    // 状态清干净，别让关菜单那一刻的按下状态漏到下一次
    for (int i = 0; i < 5; ++i) {
        g_pendingButtons[i] = false;
        g_appliedButtons[i] = false;
    }
    g_pendingWheel.store(0.0f);
}

bool CursorIsMenuOpen() {
    return g_menuOpen;
}

void CursorOnRawInput(LPARAM lParam) {
    if (!g_menuOpen) { return; }

    RAWINPUT raw{};
    UINT size = sizeof(raw);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1)) { return; }
    if (raw.header.dwType != RIM_TYPEMOUSE) { return; }

    // 远程桌面/平板会报绝对坐标，这种直接丢掉，不然光标会跳
    if (raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) { return; }

    g_rawSeen = true;
    g_x += static_cast<float>(raw.data.mouse.lLastX);
    g_y += static_cast<float>(raw.data.mouse.lLastY);
}

void CursorOnRawDelta(int dx, int dy) {
    if (!g_menuOpen) { return; }

    g_rawSeen = true;
    g_x += static_cast<float>(dx);
    g_y += static_cast<float>(dy);
}

void CursorOnRawButtons(unsigned short flags) {
    if (!g_menuOpen) { return; }

    if (flags & RI_MOUSE_LEFT_BUTTON_DOWN) { g_pendingButtons[0] = true; }
    if (flags & RI_MOUSE_LEFT_BUTTON_UP) { g_pendingButtons[0] = false; }
    if (flags & RI_MOUSE_RIGHT_BUTTON_DOWN) { g_pendingButtons[1] = true; }
    if (flags & RI_MOUSE_RIGHT_BUTTON_UP) { g_pendingButtons[1] = false; }
    if (flags & RI_MOUSE_MIDDLE_BUTTON_DOWN) { g_pendingButtons[2] = true; }
    if (flags & RI_MOUSE_MIDDLE_BUTTON_UP) { g_pendingButtons[2] = false; }
    if (flags & RI_MOUSE_BUTTON_4_DOWN) { g_pendingButtons[3] = true; }
    if (flags & RI_MOUSE_BUTTON_4_UP) { g_pendingButtons[3] = false; }
    if (flags & RI_MOUSE_BUTTON_5_DOWN) { g_pendingButtons[4] = true; }
    if (flags & RI_MOUSE_BUTTON_5_UP) { g_pendingButtons[4] = false; }
}

void CursorOnRawWheel(short delta) {
    if (!g_menuOpen) { return; }

    g_pendingWheel.store(g_pendingWheel.load() + static_cast<float>(delta));
}

void CursorOnMouseMove(LPARAM lParam) {
    // 有 WM_INPUT 就别用这条，不然位移会算两遍
    if (!g_menuOpen || g_rawSeen) { return; }

    const POINT cur{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

    RECT rc{};
    if (!g_hwnd || !GetClientRect(g_hwnd, &rc)) { return; }

    const POINT center{ (rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2 };

    // 游戏把光标拉回中心的那一下不是玩家移动，丢掉，但记住"下一段是从中心出发的"
    if (cur.x == center.x && cur.y == center.y) {
        g_afterWarp = true;
        g_lastPos = cur;
        return;
    }

    if (g_afterWarp) {
        g_x += static_cast<float>(cur.x - center.x);
        g_y += static_cast<float>(cur.y - center.y);
        g_afterWarp = false;
    } else {
        g_x += static_cast<float>(cur.x - g_lastPos.x);
        g_y += static_cast<float>(cur.y - g_lastPos.y);
    }

    g_lastPos = cur;
}

bool CursorShouldBlockMessage(UINT msg) {
    if (!g_menuOpen) { return false; }

    switch (msg) {
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            return true;
        // 键盘：菜单开着时别让 WASD 把人拖着走
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_SYSCHAR:
        case WM_UNICHAR:
        case WM_DEADCHAR:
            return true;
        default:
            return false;
    }
}

// 游戏是不是正把光标显示出来（大厅、ESC 菜单）
static bool GameCursorVisible() {
    CURSORINFO info{};
    info.cbSize = sizeof(info);
    return GetCursorInfo(&info) && (info.flags & CURSOR_SHOWING);
}

void CursorUpdate() {
    ImGuiIO& io = ImGui::GetIO();

    if (!g_menuOpen) {
        io.MouseDrawCursor = false;
        return;
    }

    // 游戏自己显示了光标：直接用系统光标，别再画一个软件箭头出来
    if (GameCursorVisible()) {
        io.MouseDrawCursor = false;

        POINT pos{};
        if (GetCursorPos(&pos) && g_hwnd && ScreenToClient(g_hwnd, &pos)) {
            io.AddMousePosEvent(static_cast<float>(pos.x), static_cast<float>(pos.y));
        }
    } else {
        io.MouseDrawCursor = true;

        if (io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f) {
            if (g_needCenter) {
                g_x = io.DisplaySize.x * 0.5f;
                g_y = io.DisplaySize.y * 0.5f;
                g_needCenter = false;
            }

            if (g_x < 0.0f) { g_x = 0.0f; }
            if (g_y < 0.0f) { g_y = 0.0f; }
            if (g_x > io.DisplaySize.x) { g_x = io.DisplaySize.x; }
            if (g_y > io.DisplaySize.y) { g_y = io.DisplaySize.y; }

            // 必须在后端 NewFrame 之后调用：后端会用系统坐标兜底，这一句要压过它
            io.AddMousePosEvent(g_x, g_y);
        }
    }

    // 游戏走 raw input，ImGui 的点击只能从这里拿
    for (int i = 0; i < 5; ++i) {
        const bool want = g_pendingButtons[i].load();
        if (want != g_appliedButtons[i]) {
            g_appliedButtons[i] = want;
            io.AddMouseButtonEvent(i, want);
        }
    }

    const float wheel = g_pendingWheel.exchange(0.0f);
    if (wheel != 0.0f) { io.AddMouseWheelEvent(0.0f, wheel / WHEEL_DELTA); }
}
