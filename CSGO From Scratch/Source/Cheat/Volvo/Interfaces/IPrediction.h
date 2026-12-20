#pragma once

#include <cstdint>

#include <Utility/Memory/Memory.h>

class CEntity;
class CUserCmd;

// game/shared/imovehelper.h
class IMoveHelper
{
public:
	void SetHost(CEntity* Host) noexcept
	{
		GetMemory()->Call<void>(this, 1, Host);
	}
};

// game/shared/igamemovement.h
class IGameMovement
{
public:
	void ProcessMovement(CEntity* Player, void* MoveData) noexcept
	{
		GetMemory()->Call<void>(this, 1, Player, MoveData);
	}

	void Reset() noexcept
	{
		GetMemory()->Call<void>(this, 2);
	}

	void StartTrackPredictionErrors(CEntity* Player) noexcept
	{
		GetMemory()->Call<void>(this, 3, Player);
	}

	void FinishTrackPredictionErrors(CEntity* Player) noexcept
	{
		GetMemory()->Call<void>(this, 4, Player);
	}
};

// game/client/prediction.h (CPrediction)
class IPrediction
{
public:
	void SetupMove(CEntity* Player, CUserCmd* Cmd, IMoveHelper* Helper, void* MoveData) noexcept
	{
		GetMemory()->Call<void>(this, 20, Player, Cmd, Helper, MoveData);
	}

	void FinishMove(CEntity* Player, CUserCmd* Cmd, void* MoveData) noexcept
	{
		GetMemory()->Call<void>(this, 21, Player, Cmd, MoveData);
	}

	// vtable 0, m_hLastGround 4, m_bInPrediction 8, ..., m_Split[0].m_bFirstTimePredicted 0x18
	bool& InPrediction() noexcept
	{
		return *reinterpret_cast<bool*>(reinterpret_cast<std::uintptr_t>(this) + 0x8);
	}

	bool& IsFirstTimePredicted() noexcept
	{
		return *reinterpret_cast<bool*>(reinterpret_cast<std::uintptr_t>(this) + 0x18);
	}
};
