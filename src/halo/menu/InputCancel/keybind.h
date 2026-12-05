//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_KEYBIND_H
#define HALOFORCS2_KEYBIND_H

#include <cstddef>
#include <windows.h>

// 进入捕获状态：下一次按下的键会被记录，不传给热键也不传给游戏。
// owner 用来区分是谁发起的绑定（两个窗口同时绑键时不会抢），一般传 this。
void KeyBindBegin(const void* owner);
bool KeyBindIsCapturing(const void* owner);

// 取走捕获到的 VK 码，没有就返回 0（取一次就清空，只有 owner 对得上才给）
int KeyBindTake(const void* owner);

// WndProc 里调用：捕获期间吃掉按键，返回 true 表示这次消息已消费
bool KeyBindHandleMessage(UINT msg, WPARAM wParam);

// 把 VK 码变成看得懂的名字，out 至少 16 字节
void KeyBindName(int vk, char* out, size_t size);

#endif //HALOFORCS2_KEYBIND_H
