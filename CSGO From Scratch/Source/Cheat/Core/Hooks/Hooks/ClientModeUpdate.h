#pragma once

// IClientMode::Update (48), once a frame: ClientModeCSNormal::Update -> UpdatePostProcessingEffects,
// which picks the "zoomed_sniper" / "zoomed_rifle" post-process effect (scripts/postprocess.txt:
// vignette blur + screen blur) while GetFOV() != GetDefaultFOV() && m_bIsScoped.
using ClientModeUpdateFn = void(__thiscall*)(void*);
inline ClientModeUpdateFn ClientModeUpdateOriginal = nullptr;
void __fastcall ClientModeUpdateHook(void* This, void* Edx);
