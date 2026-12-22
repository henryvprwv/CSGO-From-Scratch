#pragma once

#include <Volvo/Classes/CViewSetup.h>

using OverrideView = void(__thiscall*)(void*, CViewSetup*);
inline OverrideView OverrideViewOriginal = nullptr;

void __stdcall OverrideViewHook(CViewSetup* ViewSetup);