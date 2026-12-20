#include "ModelRender.h"

#include <Features/Visuals/Glow.h>

void __fastcall DrawModelExecuteHook(IVModelRender* This, void* Edx, void* Context, const void* State,
	const ModelRenderInfo_t& Info, matrix3x4_t* Bones)
{
	if (GetChams()->OnDrawModelExecute(This, DrawModelExecuteOriginal, Context, State, Info, Bones))
		return;

	DrawModelExecuteOriginal(This, Context, State, Info, Bones);
}

bool __fastcall DoPostScreenEffectsHook(void* This, void* Edx, const void* Setup)
{
	GetGlow()->OnPostScreenEffects();

	return DoPostScreenEffectsOriginal(This, Setup);
}
