//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_PATTERNSCAN_H
#define HALOFORCS2_PATTERNSCAN_H

#include <cstdint>

// 在指定模块里按特征码找地址，? 表示通配。找不到返回 0。
// 用法：PatternScan("client.dll", "85 D2 0F 85 ? ? ? ?")
uintptr_t PatternScan(const char* moduleName, const char* signature);

#endif //HALOFORCS2_PATTERNSCAN_H
