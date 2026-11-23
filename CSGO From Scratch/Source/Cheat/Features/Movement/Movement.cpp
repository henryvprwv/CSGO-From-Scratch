#include "Movement.h"

#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Core/Interfaces/Interfaces.h>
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
	this->EdgeJump(Cmd);
	this->BunnyHop(Cmd);
	this->FastLadder(Cmd);
	this->LadderBounce(Cmd);
	this->QuickStop(Cmd, false);
}

void Movement::BunnyHop(CUserCmd* Cmd)
{
    auto pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetMoveType() == MOVETYPE_LADDER) return;

    if (!(pLocal->GetFlags() & FL_ONGROUND))
        Cmd->Buttons &= ~IN_JUMP;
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

void Movement::QuickStop(CUserCmd* Cmd, bool ShouldStopNow)
{
	if (Cmd->Buttons & IN_JUMP) return; // fucks with bhop a lil otherwise

	auto pLocal = CEntity::GetLocalPlayer();

	auto Movetype = pLocal->GetMoveType();

	if (Movetype == MOVETYPE_LADDER || Movetype == MOVETYPE_NOCLIP) return;

	if (!ShouldStopNow)
		if (Cmd->Buttons & (IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK)) return;
		else
			Cmd->Buttons &= ~(IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK);

	if (!(pLocal->GetFlags() & FL_ONGROUND)) return;

	auto Velocity = pLocal->GetVelocity();
	auto Speed = pLocal->GetSpeed();

	Vector Direction = Velocity.ToAngle();
	Direction.Y -= Cmd->ViewAngles.Y;

	Vector FinalDir;
	FinalDir.X = std::cos(Direction.X * (std::numbers::pi_v<float> / 180.0f)) *
		std::cos(Direction.Y * (std::numbers::pi_v<float> / 180.0f));
	FinalDir.Y = std::cos(Direction.X * (std::numbers::pi_v<float> / 180.0f)) *
		std::sin(Direction.Y * (std::numbers::pi_v<float> / 180.0f));

	FinalDir = FinalDir * -Speed;

	FinalDir.X = std::clamp(FinalDir.X, -450.0f, 450.0f);
	FinalDir.Y = std::clamp(FinalDir.Y, -450.0f, 450.0f);

	Cmd->ForwardMove = FinalDir.X;
	Cmd->SideMove = -FinalDir.Y;
}
