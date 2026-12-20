#include "Removals.h"

#include <cstring>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IMaterialSystem.h>

Removals* GetRemovals()
{
	static Removals GRemovals{};
	return &GRemovals;
}

namespace
{
	constexpr const char* SmokeMaterialNames[4] = {
		"particle/vistasmokev1/vistasmokev1_fire",
		"particle/vistasmokev1/vistasmokev1_smokegrenade",
		"particle/vistasmokev1/vistasmokev1_emods",
		"particle/vistasmokev1/vistasmokev1_emods_impactdust",
	};

	IMaterial* Find(const char* Name, const char* Group)
	{
		auto Material = GetInterfaces()->MaterialSystem->FindMaterial(Name, Group, false);
		return (Material && !Material->IsErrorMaterial()) ? Material : nullptr;
	}

	CEntity* LocalAlive()
	{
		auto I = GetInterfaces();
		if (!I->Engine->IsInGame()) return nullptr;
		auto Local = CEntity::GetLocalPlayer();
		return (Local && Local->IsAlive()) ? Local : nullptr;
	}
}

void Removals::SetMaterials(bool NoSmoke, bool NoScopeBlur)
{
	if (!MaterialsSearched)
	{
		MaterialsSearched = true;
		for (int I = 0; I < 4; ++I)
			SmokeMaterials[I] = Find(SmokeMaterialNames[I], "ClientEffect textures");
		ScopeBlur = Find("dev/scope_bluroverlay", "Other textures");
	}

	// only touch the flag when the setting changes, so materials we never hid stay as the game has them
	if (NoSmoke != SmokeHidden)
	{
		for (auto Material : SmokeMaterials)
			if (Material) Material->SetMaterialVarFlag(MATERIAL_VAR_NO_DRAW, NoSmoke);
		SmokeHidden = NoSmoke;
	}

	if (NoScopeBlur != BlurHidden)
	{
		if (ScopeBlur) ScopeBlur->SetMaterialVarFlag(MATERIAL_VAR_NO_DRAW, NoScopeBlur);
		BlurHidden = NoScopeBlur;
	}
}

void Removals::Shutdown()
{
	if (SmokeHidden)
		for (auto Material : SmokeMaterials)
			if (Material) Material->SetMaterialVarFlag(MATERIAL_VAR_NO_DRAW, false);
	if (BlurHidden && ScopeBlur)
		ScopeBlur->SetMaterialVarFlag(MATERIAL_VAR_NO_DRAW, false);
	SmokeHidden = BlurHidden = false;
}

void Removals::OnRenderStartBefore()
{
	const auto& S = GetConfig()->Removals;

	using Keybinds::IsOn;
	const bool NoSmoke = IsOn(S.Smoke, S.SmokeBind);
	const bool NoScope = IsOn(S.Scope, S.ScopeBind);

	// materials are global, so they follow the setting even in menus
	if (GetInterfaces()->Engine->IsInGame())
		SetMaterials(NoSmoke, NoScope);

	auto Local = LocalAlive();
	if (!Local) { FlashZeroed = false; return; }

	// flash: the server sets m_flFlashMaxAlpha to 255 on each flash, so hold it at 0 every frame
	if (IsOn(S.Flash, S.FlashBind))
	{
		Local->FlashMaxAlpha() = 0.f;
		FlashZeroed = true;
	}
	else if (FlashZeroed)
	{
		Local->FlashMaxAlpha() = 255.f;
		FlashZeroed = false;
	}

	// recoil: the camera (SetUpView, inside this stage) adds both punches; put them back afterwards
	if (IsOn(S.VisualRecoil, S.VisualRecoilBind))
	{
		SavedViewPunch = Local->ViewPunchAngle();
		SavedAimPunch = Local->AimPunchAngle();
		Local->ViewPunchAngle() = { 0.f, 0.f, 0.f };
		Local->AimPunchAngle() = { 0.f, 0.f, 0.f };
		PunchZeroed = true;
	}
}

void Removals::OnRenderStartAfter()
{
	if (PunchZeroed)
	{
		if (auto Local = LocalAlive())
		{
			Local->ViewPunchAngle() = SavedViewPunch;
			Local->AimPunchAngle() = SavedAimPunch;
		}
		PunchZeroed = false;
	}

	const auto& R = GetConfig()->Removals;
	if (!Keybinds::IsOn(R.Smoke, R.SmokeBind) || !GetInterfaces()->Engine->IsInGame()) return;

	// CCSViewRender::RenderSmokeOverlay starts with mov edx, [g_SmokeGrenadeHandles.Count()]
	if (!SmokeCountSearched)
	{
		SmokeCountSearched = true;
		if (auto Address = GetMemory()->FindPattern("client.dll", "55 8B EC 83 EC 08 8B 15 ? ? ? ? 0F 57 C0"))
			SmokeCount = *reinterpret_cast<int**>(Address + 8);
	}

	// only for the render (between RENDER_START and RENDER_END no smoke grenades are added or removed)
	if (SmokeCount)
	{
		SavedSmokeCount = *SmokeCount;
		*SmokeCount = 0;
		SmokeCountZeroed = true;
	}
}

void Removals::OnRenderEndBefore()
{
	if (SmokeCountZeroed && SmokeCount)
		*SmokeCount = SavedSmokeCount;
	SmokeCountZeroed = false;
}

void Removals::DrawScopeLines()
{
	const auto& S = GetConfig()->Removals;
	if (!Keybinds::IsOn(S.Scope, S.ScopeBind) || !S.ScopeLines) return;

	auto Local = LocalAlive();
	if (!Local || !Local->IsScoped()) return;

	auto Weapon = Local->GetActiveWeapon();
	if (!Weapon || Weapon->GetWeaponType() != WEAPONTYPE_SNIPER_RIFLE) return;

	auto I = GetInterfaces();
	int W = 0, H = 0;
	I->Engine->GetScreenSize(W, H);

	I->Surface->DrawSetColor(static_cast<int>(S.ScopeLineColor[0] * 255.f), static_cast<int>(S.ScopeLineColor[1] * 255.f),
		static_cast<int>(S.ScopeLineColor[2] * 255.f), static_cast<int>(S.ScopeLineColor[3] * 255.f));
	I->Surface->DrawLine(0, H / 2, W, H / 2);
	I->Surface->DrawLine(W / 2, 0, W / 2, H);
}
