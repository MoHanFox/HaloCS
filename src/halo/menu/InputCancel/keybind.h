//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_KEYBIND_H
#define HALOFORCS2_KEYBIND_H

#include <windows.h>

// 进入捕获状态：下一次按下的键会被记录，不传给热键也不传给游戏
void KeyBindBegin();
bool KeyBindIsCapturing();

// 取走捕获到的 VK 码，没有就返回 0（取一次就清空）
int KeyBindTake();

// WndProc 里调用：捕获期间吃掉按键，返回 true 表示这次消息已消费
bool KeyBindHandleMessage(UINT msg, WPARAM wParam);

#endif //HALOFORCS2_KEYBIND_H
