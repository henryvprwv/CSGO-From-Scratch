#include <Features/Misc/Misc.h>
#include "AntiAim.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <random>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Utility/Math/Geometry.h>
#include <Utility/Math/Math.h>

namespace
{
	constexpr short WeaponRevolver = 64;

	// manual direction keys, same order as AntiAim::ManualSide - 1

	float NormalizeYaw(float Yaw)
	{
		while (Yaw > 180.f) Yaw -= 360.f;
		while (Yaw < -180.f) Yaw += 360.f;
		return Yaw;
	}

	float JitterOffset(int CommandNumber, int Pattern, int Interval, float Range)
	{
		const int Step = std::max(CommandNumber, 0) / std::clamp(Interval, 1, MaxJitterInterval);
		const float HalfRange = std::isfinite(Range) ? std::clamp(Range, 0.f, 180.f) * 0.5f : 0.f;
		switch (Pattern)
		{
		case 1: // sweep across the range
			return static_cast<float>(Step % 3 - 1) * HalfRange;
		case 2:
		{
			// Use one sample per interval so revisiting the same command keeps the same angle.
			std::mt19937 Random(static_cast<std::mt19937::result_type>(Step));
			return std::uniform_real_distribution<float>(-HalfRange, HalfRange)(Random);
		}
		default:
			return (Step & 1) ? HalfRange : -HalfRange;
		}
	}

	// keeps the movement the player asked for after the command's yaw changed
	void FixMovement(CUserCmd* Cmd, float OldYaw)
	{
		const float Old = OldYaw * Geometry::Deg2Rad;
		const float New = Cmd->ViewAngles.Y * Geometry::Deg2Rad;

		const float WorldX = Cmd->ForwardMove * std::cos(Old) + Cmd->SideMove * std::sin(Old);
		const float WorldY = Cmd->ForwardMove * std::sin(Old) - Cmd->SideMove * std::cos(Old);

		Cmd->ForwardMove = Clamp(WorldX * std::cos(New) + WorldY * std::sin(New), -450.f, 450.f);
		Cmd->SideMove = Clamp(WorldX * std::sin(New) - WorldY * std::cos(New), -450.f, 450.f);
	}
}

AntiAim* GetAntiAim()
{
	static AntiAim GAntiAim{};
	return &GAntiAim;
}

bool AntiAim::GetSentAngles(Vector& Out) const
{
	if (!HasSentAngles || !Keybinds::IsOn(GetConfig()->AntiAim)) return false;
	Out = SentAngles;
	return true;
}

void AntiAim::OnCreateMove(CUserCmd* Cmd)
{
	const auto& S = GetConfig()->AntiAim;

	// read the keys even while it is off, so a press is never half-seen when it is switched on
	this->UpdateManualKeys();

	if (!Keybinds::IsOn(S)) return;

	auto Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	if (!this->ShouldRun(Cmd, Local)) return;

	const float OldYaw = Cmd->ViewAngles.Y;

	Vector Angles = Cmd->ViewAngles;
	Angles.X = this->Pitch(Cmd);
	Angles.Y = this->Yaw(Cmd, this->BaseYaw(Cmd, Local));

	Cmd->ViewAngles = Geometry::SanitizeAngles(Angles);
	FixMovement(Cmd, OldYaw);
}

bool AntiAim::ShouldRun(CUserCmd* Cmd, CEntity* Local) const
{
	const auto MoveType = Local->GetMoveType();
	if (MoveType == MOVETYPE_LADDER || MoveType == MOVETYPE_NOCLIP) return false;

	// freeze time: nobody can shoot yet, and the anti-aim only spins the model in the buy zone
	if (GetMisc()->IsFreezeTime()) return false;

	// pressing E on doors, bombs, hostages: needs the real view direction
	if (Cmd->Buttons & IN_USE) return false;

	auto Weapon = Local->GetActiveWeapon();
	if (!Weapon) return true;

	const int Type = Weapon->GetWeaponType();

	// grenades go where the command looks on the tick they leave the hand (m_fThrowTime is set
	// from releasing until then)
	if (Type == WEAPONTYPE_GRENADE)
		return Weapon->GetThrowTime() <= 0.f;

	// knife slashes and stabs, revolver cocking, planting
	if (Type == WEAPONTYPE_KNIFE || Type == WEAPONTYPE_C4 || Weapon->GetItemDefinitionIndex() == WeaponRevolver)
		return !(Cmd->Buttons & (IN_ATTACK | IN_ATTACK2));

	if (!(Cmd->Buttons & IN_ATTACK)) return true;

	// IN_ATTACK held: only the tick the gun can really fire needs the aim
	auto I = GetInterfaces();
	const float Curtime = GetEnginePrediction()->IsActive() ? GetEnginePrediction()->GetCurtime()
		: Local->GetTickBase() * I->GlobalVars->IntervalPerTick;
	const bool CanShoot = Weapon->GetClip() > 0 && Curtime >= Weapon->GetNextPrimaryAttack() && Curtime >= Local->GetNextAttack();

	return !CanShoot;
}

void AntiAim::UpdateManualKeys()
{
	// only while the game window has focus, so typing elsewhere doesn't flip it
	const auto& S = GetConfig()->AntiAim;
	const int ManualKeys[3] = { S.ManualLeft, S.ManualRight, S.ManualBack };

	for (int K = 0; K < 3; ++K)
	{
		const bool Down = ManualKeys[K] && Keybinds::IsKeyDown(ManualKeys[K]);
		if (Down && !KeyWasDown[K])
			ManualSide = (ManualSide == K + 1) ? 0 : K + 1;   // same key again turns it off
		KeyWasDown[K] = Down;
	}
}

float AntiAim::BaseYaw(CUserCmd* Cmd, CEntity* Local) const
{
	const auto& S = GetConfig()->AntiAim;
	const float ViewYaw = Cmd->ViewAngles.Y;

	if (S.YawBase != 1) return ViewYaw;

	// at targets: face the enemy closest to the crosshair (in yaw), so "backward" points away from them
	auto I = GetInterfaces();
	const Vector Eye = Local->GetEyePosition();

	float BestDelta = 360.f;
	float BestYaw = ViewYaw;

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		auto Entity = I->EntityList->GetClientEntity(Index);
		if (!Entity || Entity == Local || Entity->IsDormant() || !Entity->IsAlive()) continue;

		const int Team = Entity->GetTeam();
		if (Team < 2 || Team == Local->GetTeam()) continue;

		const float Yaw = (Entity->GetAbsOrigin() - Eye).ToAngle().Y;
		const float Delta = std::fabs(NormalizeYaw(Yaw - ViewYaw));
		if (Delta < BestDelta)
		{
			BestDelta = Delta;
			BestYaw = Yaw;
		}
	}

	return BestYaw;
}

float AntiAim::Pitch(CUserCmd* Cmd) const
{
	switch (GetConfig()->AntiAim.Pitch)
	{
	case 1: return 89.f;                                    // down
	case 2: return -89.f;                                   // up
	case 3: return 0.f;                                     // zero
	case 4: return (Cmd->CommandNumber & 1) ? 89.f : -89.f; // jitter
	default: return Cmd->ViewAngles.X;                      // off
	}
}

float AntiAim::Yaw(CUserCmd* Cmd, float Base)
{
	const auto& S = GetConfig()->AntiAim;

	// a manual direction replaces the yaw mode (and the base keeps following the view / target)
	switch (ManualSide)
	{
	case 1: return NormalizeYaw(Base + 90.f);
	case 2: return NormalizeYaw(Base - 90.f);
	case 3: return NormalizeYaw(Base + 180.f);
	default: break;
	}

	float Yaw = Base + S.YawOffset;

	switch (S.Yaw)
	{
	case 1: // backward
		Yaw += 180.f;
		break;
	case 2: // spin
		SpinYaw = NormalizeYaw(SpinYaw + S.SpinSpeed);
		Yaw += SpinYaw;
		break;
	case 3: // jitter around backward
		Yaw += 180.f + JitterOffset(Cmd->CommandNumber, S.JitterPattern, S.JitterInterval, S.JitterRange);
		break;
	case 4: // sideways
		Yaw += 90.f;
		break;
	default: // off: just the offset
		break;
	}

	return NormalizeYaw(Yaw);
}
