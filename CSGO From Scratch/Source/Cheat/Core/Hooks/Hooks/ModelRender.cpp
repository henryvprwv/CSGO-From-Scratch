#include "ModelRender.h"

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Features/Visuals/Glow.h>

namespace
{
	// Studio model flags from public/model_types.h.
	constexpr unsigned StudioRender = 0x00000001;
	constexpr unsigned StudioTwoPass = 0x00000008;
	constexpr unsigned StudioTransparency = 0x80000000;
	constexpr unsigned StudioSkipDecals = 0x10000000;
	constexpr unsigned StudioDepthPasses = 0x01000000 | 0x02000000 | 0x08000000 | 0x20000000 | 0x40000000;

	IMaterial* FindHealthGlowMaterial()
	{
		auto Material = GetInterfaces()->MaterialSystem->FindMaterial("dev/glow_health_color", "Other textures", false);
		return Material && !Material->IsErrorMaterial() ? Material : nullptr;
	}
}

void __fastcall DrawModelExecuteHook(IVModelRender* This, void* Edx, void* Context, const void* State,
	const ModelRenderInfo_t& Info, matrix3x4_t* Bones)
{
	const unsigned Flags = Info.Flags;
	float Alpha = 0.f;
	// Translucent materials only draw in the second pass of a two-pass model.
	if ((Flags & StudioRender) && !(Flags & StudioDepthPasses)
		&& (!(Flags & StudioTwoPass) || (Flags & StudioTransparency)))
	{
		Alpha = GetGlow()->DamageFlashAlpha(Info);
		if (Alpha > 0.f && This->IsForcedMaterialOverride()) Alpha = 0.f;
	}

	if (!GetChams()->OnDrawModelExecute(This, DrawModelExecuteOriginal, Context, State, Info, Bones))
		DrawModelExecuteOriginal(This, Context, State, Info, Bones);

	if (Alpha <= 0.f) return;
	const auto Material = FindHealthGlowMaterial();
	if (!Material || Material->GetMaterialVarFlag(MATERIAL_VAR_NO_DRAW)) return;

	// Reuse the same mesh and bones so the red fade is clipped to the rendered player.
	auto OverlayInfo = Info;
	OverlayInfo.Flags |= StudioSkipDecals;
	const float OriginalAlpha = Material->GetAlphaModulation();
	Material->AlphaModulate(Alpha);
	This->ForcedMaterialOverride(Material);
	DrawModelExecuteOriginal(This, Context, State, OverlayInfo, Bones);
	This->ForcedMaterialOverride(nullptr);
	Material->AlphaModulate(OriginalAlpha);
}

bool __fastcall DoPostScreenEffectsHook(void* This, void* Edx, const void* Setup)
{
	GetGlow()->OnPostScreenEffects();

	// The native health quad can use an unset stencil reference when both glow flags are set.
	const auto Interfaces = GetInterfaces();
	IMaterial* HealthGlow = nullptr;
	if (Keybinds::IsOn(GetConfig()->Glow) && Interfaces->Engine->IsInGame())
		HealthGlow = FindHealthGlowMaterial();
	const bool HideHealthGlow = HealthGlow && !HealthGlow->GetMaterialVarFlag(MATERIAL_VAR_NO_DRAW);
	if (HideHealthGlow) HealthGlow->SetMaterialVarFlag(MATERIAL_VAR_NO_DRAW, true);

	const bool Result = DoPostScreenEffectsOriginal(This, Setup);

	if (HideHealthGlow) HealthGlow->SetMaterialVarFlag(MATERIAL_VAR_NO_DRAW, false);
	return Result;
}
