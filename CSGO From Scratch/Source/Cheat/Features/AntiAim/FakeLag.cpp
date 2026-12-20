#include "FakeLag.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <cmath>

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>

namespace
{
	constexpr int MaxChoke = 14;
	constexpr float StillSpeed = 5.f;
	constexpr float FullSpeed = 250.f;
}

FakeLag* GetFakeLag()
{
	static FakeLag GFakeLag{};
	return &GFakeLag;
}

float FakeLag::HorizontalSpeed(CEntity* Local)
{
	const Vector Velocity = Local->GetVelocity();
	return std::sqrt(Velocity.X * Velocity.X + Velocity.Y * Velocity.Y);
}

bool FakeLag::ShouldTrigger(CEntity* Local) const
{
	const auto& S = GetConfig()->FakeLag;
	if (!Keybinds::IsActive(S.Bind)) return false;

	const float Speed = HorizontalSpeed(Local);
	const bool OnGround = (Local->GetFlags() & FL_ONGROUND) != 0;

	switch (S.Trigger)
	{
	case 1: return OnGround && Speed < StillSpeed;   // standing
	case 2: return Speed >= StillSpeed;              // moving
	case 3: return !OnGround;                        // in the air
	default: return true;                            // always
	}
}

int FakeLag::PickLimit(CEntity* Local)
{
	const auto& S = GetConfig()->FakeLag;
	const int Max = std::clamp(S.Choke, 1, MaxChoke);

	switch (S.Mode)
	{
	case 1: // adaptive: more choke the faster you move
	{
		const float Scale = std::clamp(HorizontalSpeed(Local) / FullSpeed, 0.f, 1.f);
		return std::max(1, static_cast<int>(std::lround(Max * Scale)));
	}
	case 2: // random: a new random limit each cycle
		RandomState = RandomState * 1664525u + 1013904223u;
		return 1 + static_cast<int>((RandomState >> 16) % static_cast<unsigned int>(Max));
	default:
		return Max;
	}
}

bool FakeLag::ActionHappened(CUserCmd* Cmd, CEntity* Local)
{
	bool Action = false;

	CEntity* Weapon = Local->GetActiveWeapon();
	if (Weapon != LastWeapon) Action = true;                                        // draw / switch / pick up
	LastWeapon = Weapon;

	if (Cmd->Buttons & IN_RELOAD) Action = true;
	if ((Cmd->Buttons ^ LastButtons) & (IN_ATTACK | IN_ATTACK2 | IN_USE | IN_JUMP | IN_DUCK)) Action = true;
	LastButtons = Cmd->Buttons;

	const bool OnGround = (Local->GetFlags() & FL_ONGROUND) != 0;
	if (OnGround != LastOnGround) Action = true;                                    // jumped / landed
	LastOnGround = OnGround;

	if (Weapon)
	{
		// the weapon's next attack time moves when it fires, is drawn, reloads or is inspected
		const float ReadyAt = Weapon->GetNextPrimaryAttack();
		const int Clip = Weapon->GetClip();
		if (ReadyAt != LastReadyAt || Clip != LastClip) Action = true;
		LastReadyAt = ReadyAt;
		LastClip = Clip;
	}

	return Action;
}

bool FakeLag::OnCreateMove(CUserCmd* Cmd, bool OriginalSend)
{
	const auto& S = GetConfig()->FakeLag;
	auto Local = CEntity::GetLocalPlayer();

	if (!Cmd || !S.Enabled || !Local || !Local->IsAlive() || !ShouldTrigger(Local))
	{
		Choked = 0;
		Limit = 0;
		return OriginalSend;
	}

	// let actions through right away instead of delaying the shot / scope / use
	if (S.SendOnAttack && (Cmd->Buttons & (IN_ATTACK | IN_ATTACK2 | IN_USE)))
	{
		Choked = 0;
		Limit = 0;
		Quiet = 16;
		ActionHappened(Cmd, Local);
		return OriginalSend;
	}

	// ... and for a moment around weapon changes, reloads, jumps and landings: the server's answer
	// to those arrives with the choke delay, and the client then re-plays the animation / movement
	if (S.SendOnAttack)
	{
		if (ActionHappened(Cmd, Local)) Quiet = 16;   // 0.25 s at 64 tick

		if (Quiet > 0)
		{
			--Quiet;
			Choked = 0;
			Limit = 0;
			return OriginalSend;
		}
	}

	// the engine already dropped this tick (choked packet / non-final tick), so leave it alone
	if (!OriginalSend)
		return false;

	if (Limit <= 0)
		Limit = PickLimit(Local);

	if (Choked < Limit)
	{
		++Choked;
		return false;
	}

	Choked = 0;
	Limit = 0;
	return true;
}
