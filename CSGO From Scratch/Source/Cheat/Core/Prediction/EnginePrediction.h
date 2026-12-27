#pragma once

#include <cstdint>

class CEntity;
class CUserCmd;

// Runs the movement part of CPrediction::RunCommand (game/client/prediction.cpp) for the
// command being built, so features between Start() and End() see the local player
// AFTER this tick's movement - the state the server's PostThink / ItemPostFrame uses.
class EnginePrediction
{
public:
	bool Start(CUserCmd* Cmd);
	void End();

	bool IsActive() const { return Active; }

	// gpGlobals->curtime while predicting: m_nTickBase * TICK_INTERVAL
	float GetCurtime() const { return PredictedCurtime; }
	float GetMoveSpeedLimit() const;

private:
	void FindPointers();

	CEntity* Player = nullptr;
	bool Active = false;
	float PredictedCurtime = 0.f;

	// restored in End()
	float OldCurtime = 0.f;
	float OldFrametime = 0.f;
	bool OldInPrediction = false;
	bool OldFirstTimePredicted = false;

	// CMoveData is ~0x100 bytes in CS:GO; extra room is harmless
	alignas(16) std::uint8_t MoveData[0x200] = {};

	bool PointersSearched = false;
	int* PredictionRandomSeed = nullptr;    // C_BaseEntity::m_nPredictionRandomSeed
	CEntity** PredictionPlayer = nullptr;   // C_BaseEntity::m_pPredictionPlayer
};

EnginePrediction* GetEnginePrediction();
