#include "Prediction.h"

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

	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal->IsAlive()) return;

	OldFlags = pLocal->GetFlags();

	OldCurrentCommand = pLocal->CurrentCommand();
	pLocal->CurrentCommand() = &CmdCpy;

	auto Globals = GetInterfaces()->GlobalVars;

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

	auto Globals = GetInterfaces()->GlobalVars;
	auto pLocal = CEntity::GetLocalPlayer();

	Globals->CurrentTime = OldCurrentTime;
	Globals->FrameTime = OldFrameTime;

	pLocal->CurrentCommand() = OldCurrentCommand;

	GetInterfaces()->MoveHelper->SetHost(nullptr);
}

Vector Prediction::PredictPositionAtCondition(CUserCmd* Cmd, int Flag, float Speed)
{
	InPrediction = true;

	auto CmdCpyLoc = *Cmd;
	CMoveData MoveLoc = {};

	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal->IsAlive() || pLocal->GetMoveType() & (MOVETYPE_LADDER | MOVETYPE_NOCLIP)) return {};

	auto OldCurrentCommandLoc = pLocal->CurrentCommand();
	pLocal->CurrentCommand() = &CmdCpy;

	auto Globals = GetInterfaces()->GlobalVars;

	auto OldCurrentTimeLoc = Globals->CurrentTime;
	auto OldFrameTimeLoc = Globals->FrameTime;

	bool ConditionMet = false;
	Vector Pos{};

	int i = 2; //ill just assume we only call this while already predicted once
	while (!ConditionMet)
	{
		Globals->CurrentTime = pLocal->TickBase() * Globals->IntervalPerTick * i;

		Globals->FrameTime = Globals->IntervalPerTick;

		GetInterfaces()->MoveHelper->SetHost(pLocal);

		GetInterfaces()->Movement->StartTrackPredictionErrors(pLocal);

		GetInterfaces()->Prediction->SetupMove(pLocal, &CmdCpyLoc, GetInterfaces()->MoveHelper, &MoveLoc);
		GetInterfaces()->Movement->ProcessMovement(pLocal, &MoveLoc);
		GetInterfaces()->Prediction->FinishMove(pLocal, &CmdCpyLoc, &MoveLoc);

		GetInterfaces()->Movement->FinishTrackPredictionErrors(pLocal);
		GetInterfaces()->Movement->Reset();

		if (Flag != -1)  ConditionMet = (pLocal->GetFlags() & Flag) != 0;

		else ConditionMet = pLocal->GetSpeed() == Speed;

		Pos = pLocal->GetAbsOrigin();
		i++;
		if (i > 1000) break;
	}

	Globals->CurrentTime = OldCurrentTimeLoc;
	Globals->FrameTime = OldFrameTimeLoc;

	pLocal->CurrentCommand() = OldCurrentCommandLoc;

	GetInterfaces()->MoveHelper->SetHost(nullptr);

	InPrediction = false;

	return Pos;
}
