#include "Memory.h"

#include <Windows.h>
#include <cctype>
#include <cstdlib>
#include <vector>

Memory* GetMemory()
{
	static Memory GMemory{};
	return &GMemory;
}

std::uint8_t* Memory::FindPattern(const char* ModuleName, const char* Pattern) noexcept
{
	const auto Module = reinterpret_cast<std::uint8_t*>(GetModuleHandleA(ModuleName));
	if (!Module) return nullptr;

	const auto Dos = reinterpret_cast<IMAGE_DOS_HEADER*>(Module);
	const auto Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Module + Dos->e_lfanew);
	const std::size_t ImageSize = Nt->OptionalHeader.SizeOfImage;

	// -1 = wildcard
	std::vector<int> Bytes;
	for (const char* C = Pattern; *C;)
	{
		if (*C == ' ') { ++C; continue; }

		if (*C == '?')
		{
			Bytes.push_back(-1);
			while (*C == '?') ++C;
			continue;
		}

		char* End = nullptr;
		Bytes.push_back(static_cast<int>(std::strtoul(C, &End, 16)));
		C = End;
	}

	if (Bytes.empty() || Bytes.size() > ImageSize) return nullptr;

	for (std::size_t I = 0; I <= ImageSize - Bytes.size(); ++I)
	{
		bool Found = true;
		for (std::size_t J = 0; J < Bytes.size(); ++J)
		{
			if (Bytes[J] != -1 && Module[I + J] != static_cast<std::uint8_t>(Bytes[J]))
			{
				Found = false;
				break;
			}
		}

		if (Found) return Module + I;
	}

	return nullptr;
}
