#include "WeatherParticleBridge.h"

#if defined(_M_IX86)
__declspec(naked) void* __cdecl CreateWeatherParticle(void*, void*, const Vector*)
{
	__asm
	{
		push ebp
		mov ebp, esp
		mov eax, [ebp + 8]
		mov edx, [ebp + 12]
		xor ecx, ecx
		push -1                 // split-screen slot
		push 0                  // debug name
		push 0
		push dword ptr [ebp + 16] // aggregate position
		call eax
		add esp, 16             // the engine function does NOT pop these
		pop ebp
		ret
	}
}
#else
void* __cdecl CreateWeatherParticle(void*, void*, const Vector*) { return nullptr; }
#endif
