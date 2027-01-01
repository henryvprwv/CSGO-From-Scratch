#pragma once
#include <cstdint>

class Memory
{
public:
	template <typename Return, typename ... Arguments>
	constexpr Return Call(void* Vmt, const std::uint32_t Index, Arguments ... Args) noexcept
	{
		if (!Vmt) return Return{};
		using Function = Return(__thiscall*)(void*, decltype(Args)...);
		return (*static_cast<Function**>(Vmt))[Index](Vmt, Args...);
	}

	constexpr void* Get(void* Vmt, const std::uint32_t Index) noexcept
	{
		return (*static_cast<void***>(Vmt))[Index];
	}

	uintptr_t FindPattern(const char* ModuleName, const char* Pattern);

	template <typename Return, typename... Arguments>
	Return CallFromAddress(uintptr_t Address, void* This, Arguments... Args)
	{
		using FunctionDec = Return(__thiscall*)(void*, Arguments...);
		FunctionDec Function = reinterpret_cast<FunctionDec>(Address);

		return Function(This, Args...);
	}
};

Memory* GetMemory();
