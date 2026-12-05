//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_CURSOR_H
#define HALOFORCS2_CURSOR_H

#include <windows.h>

// 菜单开关：打开时接管鼠标，关闭时全部还给游戏
void CursorSetMenuOpen(bool open);
bool CursorIsMenuOpen();

// 记录游戏窗口，用来把屏幕坐标换成客户区坐标
void CursorSetWindow(HWND hwnd);

// WM_INPUT：菜单打开时累积原始位移（菜单关着不处理）
void CursorOnRawInput(LPARAM lParam);

// WM_MOUSEMOVE：收不到 WM_INPUT 的游戏（warp 方式接管鼠标）靠这个兜底
void CursorOnMouseMove(LPARAM lParam);

// raw input 读取入口（GetRawInputBuffer / GetRawInputData）里喂进来的位移
void CursorOnRawDelta(int dx, int dy, bool fromBuffer);

// raw input 里的按键位（RI_MOUSE_*）和滚轮。菜单开着时这些要转给 ImGui，
// 同时从游戏那份数据里清掉，不然会开火/切枪
void CursorOnRawButtons(unsigned short flags);
void CursorOnRawWheel(short delta);

// 菜单打开时需要拦截、不能给游戏的消息（点击、滚轮之类）
bool CursorShouldBlockMessage(UINT msg);

// 每帧调用，必须在 ImGui_ImplWin32_NewFrame() 之后、ImGui::NewFrame() 之前
void CursorUpdate();

// 诊断用
void CursorGetPos(float* x, float* y);
bool CursorRawSeen();
void CursorTakeRawCounters(int* bufferCalls, int* dataCalls);

#endif //HALOFORCS2_CURSOR_H
