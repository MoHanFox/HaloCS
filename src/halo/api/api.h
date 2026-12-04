#pragma once

// 注入后调用一次：缓存 client.dll 基址、本地玩家指针地址等
bool InitApi();

// 写入视角 FOV（每帧调用）
void SetFov(int fov);
