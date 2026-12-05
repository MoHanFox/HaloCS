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

// 整段 [p, p+size) 都可读吗？只看首尾两页，够用了
inline bool IsReadableRange(const void* p, size_t size) {
    if (!p || size == 0) { return false; }

    const auto start = reinterpret_cast<uintptr_t>(p);
    const auto end = start + size - 1;
    if (end < start) { return false; }

    const auto readable = [](uintptr_t addr) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(addr), &info, sizeof(info)) == 0) { return false; }
        if (info.State != MEM_COMMIT) { return false; }
        if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) { return false; }
        return true;
    };

    return readable(start) && readable(end);
}

#endif //HALOFORCS2_POINTER_H
