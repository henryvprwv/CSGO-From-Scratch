#include "EnginePrediction.h"

#include <cstring>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>

EnginePrediction* GetEnginePrediction()
{
	static EnginePrediction GEnginePrediction{};
	return &GEnginePrediction;
}

float EnginePrediction::GetMoveSpeedLimit() const
{
	if (!Active) return 0.f;
	// Legacy CMoveData::m_flMaxSpeed after ProcessMovement applies the movement limit.
	constexpr std::size_t MaxSpeedOffset = 0x38;
	float Limit;
	std::memcpy(&Limit, MoveData + MaxSpeedOffset, sizeof(Limit));
	return Limit;
}

void EnginePrediction::FindPointers()
{
	PointersSearched = true;

	// both are optional: they only stop predicted sounds/effects from playing twice
	if (auto Address = GetMemory()->FindPattern("client.dll", "8B 0D ? ? ? ? BA ? ? ? ? E8 ? ? ? ? 83 C4 04"))
		PredictionRandomSeed = *reinterpret_cast<int**>(Address + 2);

	if (auto Address = GetMemory()->FindPattern("client.dll", "89 35 ? ? ? ? F3 0F 10 48 20"))
		PredictionPlayer = *reinterpret_cast<CEntity***>(Address + 2);
}

// CPrediction::RunCommand, movement part only:
// StartCommand -> curtime/frametime -> StartTrackPredictionErrors -> SetupMove -> ProcessMovement -> FinishMove
bool EnginePrediction::Start(CUserCmd* Cmd)
{
	Active = false;

	auto I = GetInterfaces();
	if (!Cmd || !I->Prediction || !I->GameMovement || !I->MoveHelper) return false;

	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal || !pLocal->IsAlive()) return false;

	if (!PointersSearched) FindPointers();

	Player = pLocal;

	// ---- StartCommand ----
	pLocal->CurrentCommand() = Cmd;
	if (PredictionRandomSeed) *PredictionRandomSeed = Cmd->RandomSeed;
	if (PredictionPlayer) *PredictionPlayer = pLocal;

	// ---- globals ----
	OldCurtime = I->GlobalVars->CurrentTime;
	OldFrametime = I->GlobalVars->FrameTime;

	PredictedCurtime = pLocal->GetTickBase() * I->GlobalVars->IntervalPerTick;
	I->GlobalVars->CurrentTime = PredictedCurtime;
	I->GlobalVars->FrameTime = I->GlobalVars->IntervalPerTick;

	// we are re-running a command, not predicting it for the first time (no sounds/effects)
	OldInPrediction = I->Prediction->InPrediction();
	OldFirstTimePredicted = I->Prediction->IsFirstTimePredicted();
	I->Prediction->InPrediction() = true;
	I->Prediction->IsFirstTimePredicted() = false;

	I->GameMovement->StartTrackPredictionErrors(pLocal);

	// ---- movement ----
	std::memset(MoveData, 0, sizeof(MoveData));
	I->MoveHelper->SetHost(pLocal);

	I->Prediction->SetupMove(pLocal, Cmd, I->MoveHelper, MoveData);
	I->GameMovement->ProcessMovement(pLocal, MoveData);
	I->Prediction->FinishMove(pLocal, Cmd, MoveData);

	Active = true;
	return true;
}

void EnginePrediction::End()
{
	if (!Active) return;
	Active = false;

	auto I = GetInterfaces();

	I->GameMovement->FinishTrackPredictionErrors(Player);
	I->MoveHelper->SetHost(nullptr);
	I->GameMovement->Reset();

	// ---- FinishCommand ----
	Player->CurrentCommand() = nullptr;
	if (PredictionRandomSeed) *PredictionRandomSeed = -1;
	if (PredictionPlayer) *PredictionPlayer = nullptr;

	I->Prediction->InPrediction() = OldInPrediction;
	I->Prediction->IsFirstTimePredicted() = OldFirstTimePredicted;

	I->GlobalVars->CurrentTime = OldCurtime;
	I->GlobalVars->FrameTime = OldFrametime;
}
