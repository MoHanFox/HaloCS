//
// Created by MOHAN on 2026/12/5.
//

#ifndef HALOFORCS2_POINTER_H
#define HALOFORCS2_POINTER_H

#include <windows.h>
#include <cstddef>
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

// 按区间检查可读性；结构体尾部跨页时只查首地址会漏掉。
inline bool IsReadableRange(const void* p, std::size_t bytes) {
    if (!p || bytes == 0) { return false; }

    auto start = reinterpret_cast<std::uintptr_t>(p);
    if (start + bytes < start) { return false; }
    const auto end = start + bytes;

    constexpr DWORD kReadable =
            PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
            PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

    while (start < end) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(start), &info, sizeof(info)) == 0) { return false; }
        if (info.State != MEM_COMMIT) { return false; }
        if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) { return false; }
        if ((info.Protect & kReadable) == 0) { return false; }

        const auto regionEnd = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (regionEnd <= start) { return false; }
        start = regionEnd;
    }

    return true;
}

#endif //HALOFORCS2_POINTER_H
