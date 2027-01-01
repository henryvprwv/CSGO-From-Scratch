#include "Movement.h"

#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Core/Interfaces/Interfaces.h>
#include <Features/Prediction/Prediction.h>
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
	this->FastLadder(Cmd);
	this->LadderBounce(Cmd);
	this->QuickStop(Cmd, false);
	//this->CrouchBug(Cmd);
}

void Movement::OnCMPrePrediction(CUserCmd* Cmd)
{
	this->BunnyHop(Cmd);
}

void Movement::BunnyHop(CUserCmd* Cmd)
{
    CEntity* pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetMoveType() == MOVETYPE_LADDER) return;

	if (!(pLocal->GetFlags() & FL_ONGROUND))
        Cmd->Buttons &= ~IN_JUMP;			
}

void Movement::FastLadder(CUserCmd* Cmd)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();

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
	CEntity* pLocal = CEntity::GetLocalPlayer();

	if (!(pLocal->GetFlags() & FL_ONGROUND) && GetPrediction()->GetOldFlags() & FL_ONGROUND)
		Cmd->Buttons |= IN_JUMP;
}

void Movement::LadderBounce(CUserCmd* Cmd)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();

	if ((pLocal->GetFlags() & FL_ONGROUND) && (pLocal->GetMoveType() == MOVETYPE_LADDER))
		Cmd->Buttons |= IN_JUMP;
}

void Movement::CrouchBug(CUserCmd* Cmd)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetFlags() & FL_ONGROUND) return;
	if (pLocal->GetMoveType() & (MOVETYPE_LADDER | MOVETYPE_NOCLIP)) return;

	Cmd->Buttons |= IN_DUCK;

	Vector LocalPos = pLocal->GetAbsOrigin();

	Ray TraceRay;
	TraceRay.Init(LocalPos, LocalPos - Vector{ 0, 0 , 100 });
	CTraceFilter Filter{ pLocal };
	CGameTrace Trace;
	GetInterfaces()->Trace->TraceRay(TraceRay, MASK_SHOT, &Filter, &Trace);

	Vector PosNextTick = LocalPos + LocalPos * pLocal->GetVelocity();
	if (PosNextTick.Z > Trace.EndPos.Z) return;

	if (pLocal->GetAbsOrigin().Z - Trace.EndPos.Z < 10)
	{
		Cmd->Buttons &= ~IN_DUCK;
		Cmd->Buttons |= IN_JUMP;
		pLocal->HealthShotExpTime() = GetInterfaces()->GlobalVars->CurrentTime + 1.f;
	}
}

void Movement::QuickStop(CUserCmd* Cmd, bool ShouldStopNow)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();

	int Movetype = pLocal->GetMoveType();

	if (Movetype == MOVETYPE_LADDER || Movetype == MOVETYPE_NOCLIP) return;

	if (!ShouldStopNow)
		if (Cmd->Buttons & (IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK)) return;
		else
			Cmd->Buttons &= ~(IN_MOVELEFT | IN_MOVERIGHT | IN_FORWARD | IN_BACK);

	if (!(pLocal->GetFlags() & FL_ONGROUND)) return;

	Vector Velocity = pLocal->GetVelocity();
	float Speed = pLocal->GetSpeed();

	if (Speed == 0 && GetPrediction()->GetOldVelocity().Length())
	{
		Cmd->ForwardMove = 0;
		Cmd->SideMove = 0;
		return;
	}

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
