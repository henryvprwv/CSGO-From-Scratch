#include "FovChanger.h"

#include <algorithm>
#include <cmath>

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CViewSetup.h>

FovChanger* GetFovChanger()
{
	static FovChanger GFovChanger{};
	return &GFovChanger;
}

void FovChanger::OnOverrideView(CViewSetup* Setup)
{
	if (!Setup) return;

	const auto& S = GetConfig()->FovChanger;
	const bool CustomFov = Keybinds::IsOn(S);
	auto I = GetInterfaces();

	auto Local = I->Engine->IsInGame() ? CEntity::GetLocalPlayer() : nullptr;
	if (!Local || !Local->IsAlive())
	{
		Current = -1.f;
		return;
	}

	// The game scales mouse sensitivity by (zoomed fov / default fov) (CViewRender::SetUpView), so the
	// picture has to zoom by the same ratio or the mouse feels wrong. Setup->fov is the game's own fov
	// here: the default one normally, the zoom one (interpolated while the zoom changes) while scoped.
	// That is a better test than m_bIsScoped, which flips at a different moment than the zoom.
	int Default = Local->DefaultFov();
	if (Default <= 0) Default = 90;

	const float Zoom = Setup->fov / static_cast<float>(Default);

	if (!S.OverrideZoom)
	{
		Current = -1.f;
		if (!CustomFov) return;

		if (Zoom > 0.99f)
		{
			Setup->fov = S.Fov;
			return;
		}

		// zoomed: leave it alone, or zoom by the same ratio from the custom fov
		if (S.IgnoreScoped) return;
		Setup->fov = S.Fov * Zoom;
		return;
	}

	// own zoom: eased in OnRenderStartBefore (this frame), shown here
	if (Current > 0.f) Setup->fov = Current;
}

void FovChanger::OnRenderStartBefore()
{
	Faked = false;

	const auto& S = GetConfig()->FovChanger;
	auto I = GetInterfaces();
	auto Local = (S.OverrideZoom && I->Engine->IsInGame()) ? CEntity::GetLocalPlayer() : nullptr;
	if (!Local || !Local->IsAlive())
	{
		Current = -1.f;
		return;
	}

	int Default = Local->DefaultFov();
	if (Default <= 0) Default = 90;
	const float Base = Keybinds::IsOn(S) ? S.Fov : static_cast<float>(Default);

	// The weapon's m_zoomLevel (CWeaponCSBaseGun, set with the player's fov in CWeaponCSBaseGun::Zoom)
	// picks the level, our sliders the amount. The game animates its own zoom over a few frames;
	// ours eases towards the target the same way.
	int Level = 0;
	if (Local->IsScoped())
		if (CEntity* Weapon = Local->GetActiveWeapon())
			Level = Weapon->ZoomLevel();

	const float Scale = Level >= 2 ? S.ZoomScale2 : Level == 1 ? S.ZoomScale1 : 1.f;
	const float Target = Base * Scale;

	const float Dt = std::clamp(I->GlobalVars->AbsFrameTime, 0.f, 0.1f);
	if (Current <= 0.f || CurrentBase != Base) Current = Target;
	CurrentBase = Base;
	Current += (Target - Current) * (std::min)(1.f, Dt * 18.f);
	if (std::fabs(Target - Current) < 0.05f) Current = Target;

	// the game's fov for this frame: the same zoom ratio, from the default fov
	const int Fake = (std::max)(1, static_cast<int>(std::lround(Default * (Current / Base))));
	SavedFov = Local->FovTarget();
	SavedFovStart = Local->FovStart();
	Local->FovTarget() = Fake == Default ? 0 : Fake;   // 0 = default: the game then sees "not zoomed"
	Local->FovStart() = Fake;
	Faked = true;
}

void FovChanger::OnRenderStartAfter()
{
	if (!Faked) return;
	Faked = false;

	if (auto Local = CEntity::GetLocalPlayer())
	{
		Local->FovTarget() = SavedFov;
		Local->FovStart() = SavedFovStart;
	}

}
