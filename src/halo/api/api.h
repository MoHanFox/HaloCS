#pragma once

// 注入后调用一次：缓存 client.dll 基址、本地玩家指针地址等
bool InitApi();

// 写入视角 FOV
void SetFov(int fov);

// 本地玩家是不是站在地上（m_fFlags 的 FL_ONGROUND 位）
bool IsOnGround();
