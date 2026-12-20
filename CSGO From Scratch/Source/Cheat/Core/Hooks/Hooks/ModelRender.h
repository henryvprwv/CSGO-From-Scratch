#pragma once

#include <Core/Interfaces/Interfaces.h>
#include <Features/Visuals/Chams.h>

// IVModelRender::DrawModelExecute (21): chams
inline DrawModelExecuteFn DrawModelExecuteOriginal = nullptr;
void __fastcall DrawModelExecuteHook(IVModelRender* This, void* Edx, void* Context, const void* State,
	const ModelRenderInfo_t& Info, matrix3x4_t* Bones);

// IClientMode::DoPostScreenSpaceEffects (44): glow colours, set right before the game draws them
using DoPostScreenEffectsFn = bool(__thiscall*)(void*, const void*);
inline DoPostScreenEffectsFn DoPostScreenEffectsOriginal = nullptr;
bool __fastcall DoPostScreenEffectsHook(void* This, void* Edx, const void* Setup);
