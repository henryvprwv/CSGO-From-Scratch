#pragma once

#include <Volvo/Classes/Vector.h>

using EmitSound = int(__thiscall*)(void*, void*, int, int, const char*, int, const char*,
	float, float, int, int, int, const Vector*, const Vector*, void*, bool, float, int, const void*);

inline EmitSound EmitSoundOriginal = nullptr;

int __stdcall EmitSoundHook(void* filter, int iEntIndex, int iChannel, const char* pSoundEntry, int nSoundEntryHash, const char* pSample,
	float flVolume, float flAttenuation, int nSeed, int iFlags = 0, int iPitch = 100,
	const Vector* pOrigin = NULL, const Vector* pDirection = NULL, void* pUtlVecOrigins = NULL, bool bUpdatePositions = true, float soundtime = 0.0f, int speakerentity = -1, const void* params = nullptr);