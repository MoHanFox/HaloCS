//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_POINTER_H
#define HALOFORCS2_POINTER_H

#include <windows.h>
#include <cstdint>

// 解引用前先验一遍：非空、8 字节对齐、且这段内存真的可读。
// 游戏更新后偏移/原型可能对不上，拿到的就不是合法指针；
// 有这层挡着顶多不生效，不会把游戏搞崩。
inline bool IsUsablePointer(const void* p) {
    const auto value = reinterpret_cast<uintptr_t>(p);
    if (value == 0 || (value & 0x7) != 0) { return false; }

    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(p, &info, sizeof(info)) == 0) { return false; }
    if (info.State != MEM_COMMIT) { return false; }
    if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) { return false; }

    return true;
}

#endif //HALOFORCS2_POINTER_H
