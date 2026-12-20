#pragma once

#include <Volvo/Classes/CViewSetup.h>

// IClientMode::OverrideView (18): the thirdperson camera and the camera FOV
using OverrideViewFn = void(__thiscall*)(void*, CViewSetup*);
inline OverrideViewFn OverrideViewOriginal = nullptr;
void __fastcall OverrideViewHook(void* This, void* Edx, CViewSetup* Setup);
