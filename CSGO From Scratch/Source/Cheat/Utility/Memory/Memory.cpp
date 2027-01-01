#include "Memory.h"

#include <Windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

Memory* GetMemory()
{
	static Memory GMemory{};
	return &GMemory;
}

uintptr_t Memory::FindPattern(const char* ModuleName, const char* Pattern)
{
    uint8_t* base = reinterpret_cast<uint8_t*>(GetModuleHandleA(ModuleName));
    if (!base) return 0;

    std::vector<int> sig;
    for (const char* p = Pattern; *p;)
    {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?')
        {
            sig.push_back(-1);
            p += (p[1] == '?') ? 2 : 1;
            continue;
        }
        char* end = nullptr;
        unsigned long v = std::strtoul(p, &end, 16);
        if (end == p || v > 0xFF) return 0;
        sig.push_back(static_cast<int>(v));
        p = end;
    }
    if (sig.empty()) return 0;

    IMAGE_DOS_HEADER* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    IMAGE_NT_HEADERS* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    uint8_t* end = base + nt->OptionalHeader.SizeOfImage;

    uint8_t* it = std::search(base, end, sig.begin(), sig.end(), [](uint8_t byte, int s) { return s == -1 || byte == s; });

    return it != end ? reinterpret_cast<uintptr_t>(it) : 0;
}
