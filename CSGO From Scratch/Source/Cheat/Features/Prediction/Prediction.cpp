#include "Prediction.h"

#include <iostream>
#include <iomanip>

#include <Core/Interfaces/Interfaces.h>

Prediction* GetPrediction()
{
	static Prediction GPrediction;
	return &GPrediction;
}

void Prediction::Start(CUserCmd* Cmd)
{
	InPrediction = true;
	CmdCpy = *Cmd;
	Move = {};

	CEntity* pLocal = CEntity::GetLocalPlayer();
	if (!pLocal->IsAlive()) return;

	pLocal->SaveData();

	OldFlags = pLocal->GetFlags();
	OldAbsOrigin = pLocal->GetAbsOrigin();
	OldVelocity = pLocal->GetVelocity();

	OldCurrentCommand = pLocal->CurrentCommand();
	pLocal->CurrentCommand() = &CmdCpy;

	CGlobalVarsBase* Globals = GetInterfaces()->GlobalVars;

	OldCurrentTime = Globals->CurrentTime;
	OldFrameTime = Globals->FrameTime;

	Globals->CurrentTime = pLocal->TickBase() * Globals->IntervalPerTick;

	Globals->FrameTime = Globals->IntervalPerTick;

	GetInterfaces()->MoveHelper->SetHost(pLocal);

	GetInterfaces()->Movement->StartTrackPredictionErrors(pLocal);

	GetInterfaces()->Prediction->SetupMove(pLocal, &CmdCpy, GetInterfaces()->MoveHelper, &Move);
	GetInterfaces()->Movement->ProcessMovement(pLocal, &Move);
	GetInterfaces()->Prediction->FinishMove(pLocal, &CmdCpy, &Move);

	GetInterfaces()->Movement->FinishTrackPredictionErrors(pLocal);
	GetInterfaces()->Movement->Reset();
}

void Prediction::End()
{
	if (!InPrediction) return;

	CGlobalVarsBase* Globals = GetInterfaces()->GlobalVars;
	CEntity* pLocal = CEntity::GetLocalPlayer();

	pLocal->RestoreData();

	Globals->CurrentTime = OldCurrentTime;
	Globals->FrameTime = OldFrameTime;

	pLocal->CurrentCommand() = OldCurrentCommand;

	InPrediction = false;

	GetInterfaces()->MoveHelper->SetHost(nullptr);
}

void Prediction::OnCreateMove(CUserCmd* Cmd)
{
	this->PredictedLandingPos = this->PredictLandingPosition(Cmd, &this->PredictedFallDamage);
}

Vector Prediction::PredictLandingPosition(CUserCmd* Cmd, float* FallDamage)
{
	CUserCmd CmdCpyLoc = *Cmd;
	CMoveData MoveLoc = {};

	SupressSounds = true;

	CEntity* pLocal = CEntity::GetLocalPlayer();
	if (!pLocal->IsAlive() || pLocal->GetMoveType() & (MOVETYPE_LADDER | MOVETYPE_NOCLIP)) return {};

	pLocal->SaveData();

	CUserCmd* OldCurrentCommandLoc = pLocal->CurrentCommand();
	pLocal->CurrentCommand() = &CmdCpy;

	CGlobalVarsBase* Globals = GetInterfaces()->GlobalVars;

	float OldCurrentTimeLoc = Globals->CurrentTime;
	float OldFrameTimeLoc = Globals->FrameTime;

	Vector Pos{};
	Vector PrePos = pLocal->GetAbsOrigin();

	int i = 1;
	while ((pLocal->GetFlags() & FL_ONGROUND) == 0)
	{
		Globals->CurrentTime = OldCurrentTimeLoc + i * Globals->IntervalPerTick;

		Globals->FrameTime = Globals->IntervalPerTick;

		GetInterfaces()->MoveHelper->SetHost(pLocal);

		GetInterfaces()->Movement->StartTrackPredictionErrors(pLocal);

		const float FallSpeed = -pLocal->GetVelocity().Z;

		const Vector Before = pLocal->GetVelocity();

		GetInterfaces()->Prediction->SetupMove(pLocal, &CmdCpyLoc, GetInterfaces()->MoveHelper, &MoveLoc);
		GetInterfaces()->Movement->ProcessMovement(pLocal, &MoveLoc);
		GetInterfaces()->Prediction->FinishMove(pLocal, &CmdCpyLoc, &MoveLoc);

		const Vector After = pLocal->GetVelocity();

		GetInterfaces()->Movement->FinishTrackPredictionErrors(pLocal);
		GetInterfaces()->Movement->Reset();

		Pos = pLocal->GetAbsOrigin();

		*FallDamage = std::max(0.0f, FallSpeed - 580.0f) * (100.0f / 420.0f) * GetInterfaces()->ConVar->FindVar("sv_falldamage_scale")->GetFloat();

		i++;
		if (i > 1000) break;
	}

	pLocal->RestoreData();

	Globals->CurrentTime = OldCurrentTimeLoc;
	Globals->FrameTime = OldFrameTimeLoc;

	pLocal->CurrentCommand() = OldCurrentCommandLoc;

	GetInterfaces()->MoveHelper->SetHost(nullptr);

	SupressSounds = false;

	return Pos;
}
