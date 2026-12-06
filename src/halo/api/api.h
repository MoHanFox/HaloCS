#pragma once

#include "src/halo/api/interface/Input.h"

// 注入后调用一次：缓存 client.dll 基址、本地玩家指针地址等
bool InitApi();

// 写入视角 FOV
void SetFov(int fov);

// 本地玩家是不是站在地上（m_fFlags 的 FL_ONGROUND 位）
bool IsOnGround();

// 取这一 tick 的输入历史（帧历史数组里最新的一条）。
// 它是服务端做延迟补偿和命中判定的来源，改它 = 静默。
// 拿不到返回 nullptr。
IInputState* GetInputState(ICCSGOInput* input);
