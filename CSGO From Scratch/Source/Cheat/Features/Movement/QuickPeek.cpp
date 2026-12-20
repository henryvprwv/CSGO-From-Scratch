#include "QuickPeek.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <numbers>

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Interfaces/Interfaces.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Features/Movement/Movement.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>

namespace
{
	constexpr int MoveButtons = IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT;
	constexpr float Deg2Rad = std::numbers::pi_v<float> / 180.f;

	constexpr float ArriveDistance = 3.f;     // close enough: done
	constexpr float LeaveDistance = 8.f;      // "return on release" only once you actually moved away
	constexpr float StillSpeed = 5.f;

	// How far we still slide when braking from Speed on the ground (Movement::QuickStop's model:
	// friction plus a full push against the velocity). The push is taken for a 200 u/s weapon, so
	// for faster weapons this errs on the side of braking a little early.
	float BrakeDistance(float Speed, float Tick)
	{
		constexpr float StopSpeed = 80.f, Friction = 5.2f, Accelerate = 5.5f, PushSpeed = 200.f;

		float Distance = 0.f;
		for (int I = 0; I < 64 && Speed > 1.f; ++I)
		{
			Speed -= (std::max)(Speed, StopSpeed) * Friction * Tick + Accelerate * Tick * PushSpeed;
			if (Speed > 0.f) Distance += Speed * Tick;
		}
		return Distance;
	}

	bool IsGun(int WeaponType)
	{
		switch (WeaponType)
		{
		case WEAPONTYPE_PISTOL: case WEAPONTYPE_SUBMACHINEGUN: case WEAPONTYPE_RIFLE:
		case WEAPONTYPE_SHOTGUN: case WEAPONTYPE_SNIPER_RIFLE: case WEAPONTYPE_MACHINEGUN:
		case WEAPONTYPE_TASER:
			return true;
		default:
			return false;
		}
	}
}

QuickPeek* GetQuickPeek()
{
	static QuickPeek GQuickPeek{};
	return &GQuickPeek;
}

void QuickPeek::Reset()
{
	HasSpot = false;
	Returning = false;
	Braking = false;
}

void QuickPeek::OnCreateMove(CUserCmd* Cmd)
{
	const auto& S = GetConfig()->QuickPeek;
	auto Local = CEntity::GetLocalPlayer();

	const bool Held = Keybinds::IsOn(S);
	const bool AlwaysOn = S.Bind.Key == 0 || S.Bind.Mode == KeyBind::Always;
	if (!Held || !Local || !Local->IsAlive())
	{
		Reset();
		return;
	}

	const int MoveType = Local->GetMoveType();
	if (MoveType == MOVETYPE_LADDER || MoveType == MOVETYPE_NOCLIP)
	{
		Returning = false;
		Braking = false;
		return;
	}

	const Vector Origin = Local->GetAbsOrigin();
	const bool OnGround = (Local->GetFlags() & FL_ONGROUND) != 0;
	const Vector Velocity = Local->GetVelocity();
	const float Speed = std::hypot(Velocity.X, Velocity.Y);
	const bool MoveKeys = (Cmd->Buttons & MoveButtons) != 0;

	// mark the spot: when the key goes down (on the ground), or in always-on mode whenever you stand still
	if (!HasSpot || (AlwaysOn && !Returning && OnGround && Speed < StillSpeed && !MoveKeys))
	{
		if (!OnGround) return;
		Spot = Origin;
		HasSpot = true;
		Returning = false;
	}

	const float DX = Spot.X - Origin.X, DY = Spot.Y - Origin.Y;
	const float Distance = std::hypot(DX, DY);

	if (!Returning && S.ReturnOnRelease && !AlwaysOn && !MoveKeys && Distance > LeaveDistance)
		Returning = true;

	Braking = false;
	if (!Returning) return;

	// jumping / falling: keep the mark, wait until we land
	if (!OnGround) return;

	// we walk, the player doesn't
	Cmd->Buttons &= ~(MoveButtons | IN_SPEED);

	const float Tick = GetInterfaces()->GlobalVars->IntervalPerTick;

	// speed along the line to the mark (negative = moving away from it)
	const float Closing = Distance > 0.01f ? (Velocity.X * DX + Velocity.Y * DY) / Distance : 0.f;

	if (Distance < ArriveDistance || (Closing > 0.f && Distance <= BrakeDistance(Speed, Tick) + ArriveDistance))
	{
		// on the mark (or close enough that braking now lands us on it)
		Braking = true;
		Cmd->ForwardMove = 0.f;
		Cmd->SideMove = 0.f;
		GetMovement()->QuickStop(Cmd, true);

		if (Distance < ArriveDistance && Speed < StillSpeed * 4.f)
		{
			Returning = false;
			Braking = false;
		}
		return;
	}

	// full speed straight at the mark, whichever way we are looking
	const float WorldYaw = std::atan2(DY, DX) / Deg2Rad;
	const float Relative = (WorldYaw - Cmd->ViewAngles.Y) * Deg2Rad;
	Cmd->ForwardMove = std::cos(Relative) * 450.f;
	Cmd->SideMove = -std::sin(Relative) * 450.f;   // side move + is to the right
}

void QuickPeek::AfterAim(CUserCmd* Cmd)
{
	if (!HasSpot || Returning || !(Cmd->Buttons & IN_ATTACK)) return;

	auto Local = CEntity::GetLocalPlayer();
	if (!Local) return;

	CEntity* Weapon = Local->GetActiveWeapon();
	if (!Weapon || !IsGun(Weapon->GetWeaponType()) || Weapon->GetClip() <= 0) return;

	// does IN_ATTACK actually fire on this command? (same test as the ragebot)
	const float Interval = GetInterfaces()->GlobalVars->IntervalPerTick;
	const float Curtime = GetEnginePrediction()->IsActive() ? GetEnginePrediction()->GetCurtime()
		: Local->GetTickBase() * Interval;
	const float ReadyAt = (std::max)(Weapon->GetNextPrimaryAttack(), Local->GetNextAttack());

	if (Curtime >= ReadyAt)
		Returning = true;
}

void QuickPeek::OnPaintTraverse()
{
	const auto& S = GetConfig()->QuickPeek;
	if (!S.Enabled || !S.Draw || !HasSpot) return;

	auto I = GetInterfaces();
	if (!I->Engine->IsInGame()) return;

	// brighter while walking back
	const float Alpha = Returning ? 1.f : 0.6f;
	I->Surface->DrawSetColor(static_cast<int>(S.Color[0] * 255.f), static_cast<int>(S.Color[1] * 255.f),
		static_cast<int>(S.Color[2] * 255.f), static_cast<int>(S.Color[3] * Alpha * 255.f));

	constexpr int Segments = 40;
	for (float Radius : { 16.f, 15.f, 6.f })
	{
		Vector Previous{};
		bool HavePrevious = false;

		for (int Index = 0; Index <= Segments; ++Index)
		{
			const float Angle = (static_cast<float>(Index) / Segments) * 2.f * std::numbers::pi_v<float>;
			const Vector Point{ Spot.X + std::cos(Angle) * Radius, Spot.Y + std::sin(Angle) * Radius, Spot.Z + 1.f };

			Vector Screen;
			if (I->DebugOverlay->ScreenPosition(Point, Screen))
			{
				HavePrevious = false;   // behind the camera
				continue;
			}

			if (HavePrevious)
				I->Surface->DrawLine(static_cast<int>(Previous.X), static_cast<int>(Previous.Y),
					static_cast<int>(Screen.X), static_cast<int>(Screen.Y));

			Previous = Screen;
			HavePrevious = true;
		}
	}
}
