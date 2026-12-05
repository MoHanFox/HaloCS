//
// Created by MOHAN on 2026/12/5.
//

#include "src/halo/utils/memory/PatternScan.h"

#include <windows.h>
#include <cstdlib>
#include <vector>

static bool ParsePattern(const char* signature, std::vector<int>& bytes) {
    bytes.clear();

    const char* p = signature;
    while (*p) {
        while (*p == ' ') { ++p; }
        if (!*p) { break; }

        if (*p == '?') {
            bytes.push_back(-1);
            while (*p && *p != ' ') { ++p; }
            continue;
        }

        char* end = nullptr;
        const long value = std::strtol(p, &end, 16);
        if (end == p) { return false; }

        bytes.push_back(static_cast<int>(value & 0xFF));
        p = end;
    }

    return !bytes.empty();
}

uintptr_t PatternScan(const char* moduleName, const char* signature) {
    std::vector<int> bytes;
    if (!ParsePattern(signature, bytes)) { return 0; }

    HMODULE module = GetModuleHandleA(moduleName);
    if (!module) { return 0; }

    auto* base = reinterpret_cast<BYTE*>(module);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) { return 0; }

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) { return 0; }

    const size_t size = nt->OptionalHeader.SizeOfImage;
    if (size < bytes.size()) { return 0; }

    const size_t limit = size - bytes.size();

    for (size_t i = 0; i < limit; ++i) {
        bool found = true;
        for (size_t j = 0; j < bytes.size(); ++j) {
            if (bytes[j] != -1 && base[i + j] != static_cast<BYTE>(bytes[j])) {
                found = false;
                break;
            }
        }
        if (found) { return reinterpret_cast<uintptr_t>(base + i); }
    }

    return 0;
}
