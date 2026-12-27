#include "Movement.h"

#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Features/Movement/QuickPeek.h>
#include <iostream>
#include <numbers>
#include <algorithm>

Movement* GetMovement()
{
	static Movement GMovement{};
	return &GMovement;
}

void Movement::OnCreateMove(CUserCmd* Cmd)
{
	const auto& Settings = GetConfig()->Movement;

	using Keybinds::IsOn;
	if (IsOn(Settings.EdgeJump, Settings.EdgeJumpBind)) this->EdgeJump(Cmd);
	if (IsOn(Settings.BunnyHop, Settings.BunnyHopBind)) this->BunnyHop(Cmd);
	if (IsOn(Settings.AutoStrafe != 0, Settings.AutoStrafeBind)) this->AutoStrafe(Cmd);
	if (IsOn(Settings.FastLadder, Settings.FastLadderBind)) this->FastLadder(Cmd);
	if (IsOn(Settings.LadderBounce, Settings.LadderBounceBind)) this->LadderBounce(Cmd);
	if (IsOn(Settings.QuickStop, Settings.QuickStopBind)) this->QuickStop(Cmd, false);

	// CCSGameMovement::CheckParameters copies IN_DUCK into IN_BULLRUSH and takes duck speed away
	// whenever that bit changes between commands. Keeping it set means it never changes.
	if (IsOn(Settings.InfiniteDuck, Settings.InfiniteDuckBind)) Cmd->Buttons |= IN_BULLRUSH;
}

void Movement::BunnyHop(CUserCmd* Cmd)
{
    auto pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetMoveType() == MOVETYPE_LADDER) return;

    if (!(pLocal->GetFlags() & FL_ONGROUND))
        Cmd->Buttons &= ~IN_JUMP;
}

// In the air, CGameMovement::AirAccelerate caps the speed added along the wish direction at
// sv_air_max_wishspeed (30). Moving perpendicular to the velocity adds the full 30 every tick, which
// both gains speed and turns the velocity by atan(30 / speed). That is what both modes do.
void Movement::AutoStrafe(CUserCmd* Cmd)
{
	const auto& Settings = GetConfig()->Movement;

	auto pLocal = CEntity::GetLocalPlayer();
	const auto MoveType = pLocal->GetMoveType();
	if (MoveType == MOVETYPE_LADDER || MoveType == MOVETYPE_NOCLIP) return;
	if (pLocal->GetFlags() & FL_ONGROUND) return;

	// holding walk (+speed, Shift) lets you drift / slow down without the strafer fighting you
	if (Settings.StrafeStopOnShift && (Cmd->Buttons & IN_SPEED)) return;

	constexpr float MaxMove = 450.f;
	constexpr float AirWishSpeed = 30.f;      // sv_air_max_wishspeed
	constexpr float Rad2Deg = 180.f / std::numbers::pi_v<float>;
	constexpr float Deg2Rad = std::numbers::pi_v<float> / 180.f;

	if (Settings.AutoStrafe == 1)
	{
		// view angles: strafe the way the mouse is turning, like a manual strafe with perfect sync
		if (Cmd->MouseDX == 0) return;
		Cmd->ForwardMove = 0.f;
		Cmd->SideMove = Cmd->MouseDX < 0 ? -MaxMove : MaxMove;
		return;
	}

	// directional: keep accelerating towards where the movement keys point (forward with no keys),
	// whatever the mouse does
	const Vector Velocity = pLocal->GetVelocity();
	const float Speed = std::hypot(Velocity.X, Velocity.Y);

	float WishYaw = Cmd->ViewAngles.Y;
	if (Cmd->ForwardMove != 0.f || Cmd->SideMove != 0.f)
		WishYaw += std::atan2(-Cmd->SideMove, Cmd->ForwardMove) * Rad2Deg;   // side move + is to the right

	float MoveYaw;
	if (Speed < 5.f)
	{
		// barely moving: just push the way we want to go
		MoveYaw = WishYaw;
	}
	else
	{
		const float VelocityYaw = std::atan2(Velocity.Y, Velocity.X) * Rad2Deg;
		const float TurnPerTick = std::atan2(AirWishSpeed, Speed) * Rad2Deg;

		float Delta = WishYaw - VelocityYaw;
		while (Delta > 180.f) Delta -= 360.f;
		while (Delta < -180.f) Delta += 360.f;

		// far from the wanted direction: turn towards it. Close: zig-zag around it to gain speed.
		static bool Flip = false;
		float Side;
		if (std::fabs(Delta) > TurnPerTick)
			Side = Delta > 0.f ? 1.f : -1.f;
		else
		{
			Flip = !Flip;
			Side = Flip ? 1.f : -1.f;
		}

		MoveYaw = VelocityYaw + Side * 90.f;
	}

	// world direction -> this command's forward / side move
	const float Relative = (MoveYaw - Cmd->ViewAngles.Y) * Deg2Rad;
	Cmd->ForwardMove = std::cos(Relative) * MaxMove;
	Cmd->SideMove = -std::sin(Relative) * MaxMove;
}

void Movement::FastLadder(CUserCmd* Cmd)
{
	auto pLocal = CEntity::GetLocalPlayer();

	bool IsOnLadder = (pLocal->GetMoveType() == MOVETYPE_LADDER);
	static bool WasOnLadder = false;
	static Vector PreLadderAngles;

	if (IsOnLadder && !WasOnLadder)
		PreLadderAngles = Cmd->ViewAngles;

	if (IsOnLadder && WasOnLadder)
	{
		if (Cmd->Buttons & (IN_MOVERIGHT | IN_MOVELEFT)) return;

		Vector ViewAngles = { -89.f, PreLadderAngles.Y + 90.f, 0.f };
		ViewAngles.Clamp();

		Cmd->ViewAngles = ViewAngles;

		if (Cmd->Buttons & IN_FORWARD)
			Cmd->Buttons |= IN_MOVERIGHT;

		if (Cmd->Buttons & IN_BACK)
			Cmd->Buttons |= IN_MOVELEFT;
	}

	WasOnLadder = IsOnLadder;
}

void Movement::EdgeJump(CUserCmd* Cmd)
{
	auto pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetMoveType() == MOVETYPE_LADDER) return;

	const Vector& LocalPos = pLocal->GetAbsOrigin();

	int Offset = 10;

	Vector TracePoints[4]
	{
		{ LocalPos.X - Offset, LocalPos.Y - Offset, LocalPos.Z - 30.f }, // back left
		{ LocalPos.X + Offset, LocalPos.Y - Offset, LocalPos.Z - 30.f }, // front left
		{ LocalPos.X - Offset, LocalPos.Y + Offset, LocalPos.Z - 30.f }, // back right
		{ LocalPos.X + Offset, LocalPos.Y + Offset, LocalPos.Z - 30.f }, // front left
	};

	int PointsInAir = 0;

	for (int i = 0; i < 4; i++)
	{
		CGameTrace Trace;
		Ray TraceRay;
		TraceRay.Init(LocalPos, TracePoints[i]);
		CTraceFilter Filter{ pLocal };
		constexpr unsigned int Mask = CONTENTS_SOLID | CONTENTS_MOVEABLE | CONTENTS_PLAYERCLIP | CONTENTS_GRATE;

		GetInterfaces()->Trace->TraceRay(TraceRay, Mask, &Filter, &Trace);
		if (!Trace.DidHit())
			PointsInAir++;
	}

	if (PointsInAir == 4)
		Cmd->Buttons |= IN_JUMP;
}

void Movement::LadderBounce(CUserCmd* Cmd)
{
	auto pLocal = CEntity::GetLocalPlayer();

	if ((pLocal->GetFlags() & FL_ONGROUND) && (pLocal->GetMoveType() == MOVETYPE_LADDER))
		Cmd->Buttons |= IN_JUMP;
}

// Stops on the ground as fast as the movement code allows, without overshooting.
//
// One tick of CCSGameMovement::WalkMove (cs_gamemovement.cpp), standing on the ground:
//   Friction:   speed -= max(speed, sv_stopspeed 80) * sv_friction 5.2 * tick
//   Accelerate: pushing against the velocity removes up to
//               sv_accelerate 5.5 * tick * 250 * (weapon speed / 250, ducking: * 0.34) per tick,
//               however small the input is (the scale is max(250, wishspeed)).
// So pushing back while less than one full push is left reverses the direction (the old jitter).
// Push back at full strength while more than that is left after friction, then let friction
// finish. 250 is the biggest push any weapon gets, so this never overshoots.
void Movement::QuickStop(CUserCmd* Cmd, bool ShouldStopNow)
{
	if (Cmd->Buttons & IN_JUMP) return; // jumping: leave bhop alone

	// quick peek is walking us back after a shot: the aimbots' auto stop would pin us in the open
	if (ShouldStopNow && GetQuickPeek()->BlocksAutoStop()) return;

	auto pLocal = CEntity::GetLocalPlayer();

	const auto Movetype = pLocal->GetMoveType();
	if (Movetype == MOVETYPE_LADDER || Movetype == MOVETYPE_NOCLIP) return;

	constexpr int MoveButtons = IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK;

	// on its own (menu option) it only acts when you let go of the keys; forced (ragebot) always
	if (!ShouldStopNow && (Cmd->Buttons & MoveButtons)) return;
	if (ShouldStopNow) Cmd->Buttons &= ~MoveButtons;

	if (!(pLocal->GetFlags() & FL_ONGROUND)) return;

	const Vector Velocity = pLocal->GetVelocity();
	const float Speed = std::hypot(Velocity.X, Velocity.Y);

	const float Tick = GetInterfaces()->GlobalVars->IntervalPerTick;
	constexpr float StopSpeed = 80.f, Friction = 5.2f, Accelerate = 5.5f;

	const float AfterFriction = Speed - (std::max)(Speed, StopSpeed) * Friction * Tick;
	const float MaxPush = Accelerate * Tick * 250.f;

	if (AfterFriction <= MaxPush)
	{
		// friction alone gets there (or one more push would send us backwards)
		Cmd->ForwardMove = 0.f;
		Cmd->SideMove = 0.f;
		return;
	}

	// push straight against the velocity, as seen from this command's yaw
	constexpr float Deg2Rad = std::numbers::pi_v<float> / 180.f;
	const float VelocityYaw = std::atan2(Velocity.Y, Velocity.X) / Deg2Rad;
	const float Relative = (VelocityYaw - Cmd->ViewAngles.Y) * Deg2Rad;

	Cmd->ForwardMove = -std::cos(Relative) * 450.f;
	Cmd->SideMove = std::sin(Relative) * 450.f;   // side move + is to the right (yaw - 90)
}

namespace
{
	float WeaponMoveSpeed(CEntity& Local, CEntity& Weapon)
	{
		float MaxSpeed = Local.GetMaxSpeed();
		if (!(MaxSpeed > 1.f && MaxSpeed <= 320.f)) MaxSpeed = 250.f;
		constexpr short WeaponAwp = 9;
		if (Weapon.GetItemDefinitionIndex() == WeaponAwp)
			MaxSpeed = (std::min)(MaxSpeed, Local.IsScoped() ? 100.f : 200.f);
		return MaxSpeed;
	}

	Vector AccuracyStopInput(const Vector& Velocity, const Vector& Wish, float Limit, float Friction, float StopSpeed, float MaxPush)
	{
		const float Speed = std::hypot(Velocity.X, Velocity.Y);
		const float Input = std::hypot(Wish.X, Wish.Y);
		if (!std::isfinite(Speed) || !std::isfinite(Input)) return {};

		constexpr float AccurateSpeedFraction = 0.323f;
		const float Target = Limit * AccurateSpeedFraction;
		const float AfterFriction = Speed > 0.1f
			? (std::max)(0.f, Speed - (std::max)(Speed, StopSpeed) * Friction) : Speed;

		if (AfterFriction > Target)
		{
			// Ground acceleration applies a minimum push even with a small reverse input.
			// Let friction take the last step when a reverse input would overshoot zero.
			if (MaxPush <= 0.f || AfterFriction <= MaxPush) return {};
			return Velocity * (-450.f / Speed);
		}

		if (Input <= 0.f || MaxPush <= 0.f) return Wish;

		// Cap the component along the requested direction while allowing movement below the target.
		const float AlongWish = Speed > 0.f
			? (Velocity.X * Wish.X + Velocity.Y * Wish.Y) * (AfterFriction / Speed) / Input : 0.f;
		const float SafeWish = std::sqrt((std::max)(0.f, Target * Target - AfterFriction * AfterFriction + AlongWish * AlongWish));
		const float Push = std::clamp((std::min)(Input, Limit) - AlongWish, 0.f, MaxPush);
		if (AlongWish + Push <= SafeWish) return Wish;
		return Wish * (SafeWish / Input);
	}
}

void Movement::AccuracyStop(CUserCmd* Cmd, const Vector& Velocity, CEntity& Weapon)
{
	auto* Local = CEntity::GetLocalPlayer();
	if (!Local || Local->GetMoveType() != MOVETYPE_WALK || GetQuickPeek()->BlocksAutoStop()) return;
	if ((Cmd->Buttons & IN_JUMP) || (Local->GetFlags() & (FL_INWATER | FL_WATERJUMP))) return;

	const auto* Interfaces = GetInterfaces();
	const float Tick = Interfaces->GlobalVars->IntervalPerTick;
	if (!std::isfinite(Tick) || Tick <= 0.f) return;

	float Limit = GetEnginePrediction()->GetMoveSpeedLimit();
	if (!(Limit > 0.f && Limit <= 320.f)) Limit = WeaponMoveSpeed(*Local, Weapon);

	const auto Cvar = [&](const char* Name, float Default)
	{
		const auto Value = Interfaces->ReadCvarFloat(Name);
		return Value && std::isfinite(*Value) && *Value >= 0.f ? *Value : Default;
	};
	const float Friction = Cvar("sv_friction", 5.2f) * Tick;
	const float StopSpeed = Cvar("sv_stopspeed", 80.f);
	const bool Ducking = (Cmd->Buttons & IN_DUCK) || (Local->GetFlags() & FL_DUCKING);
	const bool Walking = (Cmd->Buttons & IN_SPEED) && !Ducking;
	float AccelScale = 250.f;
	if (Ducking) AccelScale *= 0.34f;
	else if (Walking) AccelScale *= 0.52f;
	else if (Cvar("sv_accelerate_use_weapon_speed", 1.f) != 0.f) AccelScale = (std::min)(Limit, AccelScale);
	const float MaxPush = Cvar("sv_accelerate", 5.5f) * Tick * AccelScale;

	const float Yaw = Cmd->ViewAngles.Y * (std::numbers::pi_v<float> / 180.f);
	const float Cos = std::cos(Yaw);
	const float Sin = std::sin(Yaw);
	const Vector LocalVelocity{ Velocity.X * Cos + Velocity.Y * Sin, Velocity.X * Sin - Velocity.Y * Cos, 0.f };
	const Vector Wish{ Cmd->ForwardMove, Cmd->SideMove, 0.f };
	const Vector Input = AccuracyStopInput(LocalVelocity, Wish, Limit, Friction, StopSpeed, MaxPush);
	if (Input.X == Wish.X && Input.Y == Wish.Y) return;

	Cmd->Buttons &= ~(IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK);
	Cmd->ForwardMove = Input.X;
	Cmd->SideMove = Input.Y;
}

std::optional<Movement::AirBrake> Movement::PlanAirStop(CEntity& Local, CEntity& Weapon, const Vector& Velocity) const
{
	if (Local.GetMoveType() != MOVETYPE_WALK || GetQuickPeek()->BlocksAutoStop()) return std::nullopt;
	if (Local.GetFlags() & (FL_INWATER | FL_WATERJUMP)) return std::nullopt;
	const float Speed = std::hypot(Velocity.X, Velocity.Y);
	if (!std::isfinite(Speed)) return std::nullopt;
	const auto Interfaces = GetInterfaces();
	const float Tick = Interfaces->GlobalVars->IntervalPerTick;
	if (Speed <= 1.f) return AirBrake{ 0.f, Tick };

	const auto AirAccelerate = Interfaces->ReadCvarFloat("sv_airaccelerate");
	if (!AirAccelerate || !std::isfinite(*AirAccelerate) || *AirAccelerate <= 0.f) return std::nullopt;

	const float Gain = *AirAccelerate * Tick;
	if (!std::isfinite(Gain) || Gain <= 0.f) return std::nullopt;
	const float MaxInput = WeaponMoveSpeed(Local, Weapon);
	const float Ticks = std::ceil(Speed / (Gain * MaxInput));
	const float StopTime = Ticks * Tick;
	constexpr float MaxLookahead = 0.25f;
	if (!std::isfinite(StopTime) || StopTime > MaxLookahead) return std::nullopt;

	return AirBrake{ (std::min)(MaxInput, Speed / Gain), StopTime };
}

void Movement::AirStop(CUserCmd* Cmd, const Vector& Velocity, const AirBrake& Brake)
{
	constexpr int MoveButtons = IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK;
	Cmd->Buttons &= ~MoveButtons;
	if (Brake.Input == 0.f)
	{
		Cmd->ForwardMove = 0.f;
		Cmd->SideMove = 0.f;
		return;
	}

	const float Yaw = Cmd->ViewAngles.Y * (std::numbers::pi_v<float> / 180.f);
	const float Scale = Brake.Input / std::hypot(Velocity.X, Velocity.Y);
	Cmd->ForwardMove = -(Velocity.X * std::cos(Yaw) + Velocity.Y * std::sin(Yaw)) * Scale;
	Cmd->SideMove = (Velocity.Y * std::cos(Yaw) - Velocity.X * std::sin(Yaw)) * Scale;
}

// Cap movement below the accuracy threshold to leave room for acceleration before the shot.
//
// Faster than that: brake, but only as hard as needed. A push against the velocity always removes the
// full acceleration (Accelerate scales by max(250, wishspeed), not by the input), so when a full brake
// would undershoot the target, push at an angle instead: |v + push| comes out at exactly the target and
// the velocity turns a little towards where the keys point. At or under it: the keys still steer, but
// the wish speed (the length of forward / side move) is capped, so the player never accelerates past it.
void Movement::SlowWalk(CUserCmd* Cmd, const Vector& Velocity, CEntity& Weapon)
{
	if (Cmd->Buttons & IN_JUMP) return;
	if (GetQuickPeek()->BlocksAutoStop()) return;

	auto pLocal = CEntity::GetLocalPlayer();
	const auto Movetype = pLocal->GetMoveType();
	if (Movetype == MOVETYPE_LADDER || Movetype == MOVETYPE_NOCLIP) return;

	const float MaxSpeed = WeaponMoveSpeed(*pLocal, Weapon);
	const int SpeedPercent = std::clamp(GetConfig()->Aim.Rage.SlowWalkSpeed, 10, 25);
	const float Target = MaxSpeed * (SpeedPercent / 100.f);

	const float Speed = std::hypot(Velocity.X, Velocity.Y);

	const float Tick = GetInterfaces()->GlobalVars->IntervalPerTick;
	constexpr float StopSpeed = 80.f, Friction = 5.2f, Accelerate = 5.5f;
	const float AfterFriction = (std::max)(0.f, Speed - (std::max)(Speed, StopSpeed) * Friction * Tick);

	if (AfterFriction > Target)
	{
		constexpr float Rad2Deg = 180.f / std::numbers::pi_v<float>;
		constexpr float Deg2Rad = std::numbers::pi_v<float> / 180.f;

		// CCSGameMovement::Accelerate: sv_accelerate * tick * min(250, weapon speed), ducking a third of that
		float Push = Accelerate * Tick * (std::min)(MaxSpeed, 250.f);
		if (pLocal->GetFlags() & FL_DUCKING) Push *= 0.34f;

		const float VelocityYaw = std::atan2(Velocity.Y, Velocity.X) * Rad2Deg;
		float PushYaw;

		if (AfterFriction - Push >= Target)
			PushYaw = VelocityYaw + 180.f;   // still too fast after a full brake: brake fully
		else
		{
			// |AF * v + Push * d| = Target  ->  cos(v, d) = (T^2 - AF^2 - P^2) / (2 AF P), always in [-1, 0) here
			const float Cos = std::clamp((Target * Target - AfterFriction * AfterFriction - Push * Push)
				/ (2.f * AfterFriction * Push), -1.f, 1.f);
			const float Angle = std::acos(Cos) * Rad2Deg;

			// turn towards the keys (no keys: either side is fine)
			float WishYaw = Cmd->ViewAngles.Y;
			if (Cmd->ForwardMove != 0.f || Cmd->SideMove != 0.f)
				WishYaw += std::atan2(-Cmd->SideMove, Cmd->ForwardMove) * Rad2Deg;
			float Delta = WishYaw - VelocityYaw;
			while (Delta > 180.f) Delta -= 360.f;
			while (Delta < -180.f) Delta += 360.f;

			PushYaw = VelocityYaw + (Delta >= 0.f ? Angle : -Angle);
		}

		const float Relative = (PushYaw - Cmd->ViewAngles.Y) * Deg2Rad;
		Cmd->ForwardMove = std::cos(Relative) * 450.f;
		Cmd->SideMove = -std::sin(Relative) * 450.f;   // side move + is to the right
		return;
	}

	const float Move = std::hypot(Cmd->ForwardMove, Cmd->SideMove);
	if (Move <= Target) return;

	const float Scale = Target / Move;
	Cmd->ForwardMove *= Scale;
	Cmd->SideMove *= Scale;
}
