//
// Created by MOHAN on 2026/12/6.
//

// 反瞄准：只改输入历史里的角度，也就是服务端做命中判定的那份数据。
// 本地镜头和模型不动（动它们会闪，试过 cmd 角度和骨骼两条路都不行）。
//
// 注册顺序在 AimBot 之前：先让反瞄准写角度，自瞄需要时再覆盖掉。
//
// 实现放在 AntiAim.h 里（全部 inline）：这个 .cpp 会被 ModuleManager.cpp
// include 进来，同时又是 CMake 里的独立编译单元，写非 inline 定义会重复符号。
// 本地可视化在 AAVisual.cpp，它只读 AntiAimSnapshot，不碰这里的逻辑。

#include "AntiAim.h"
