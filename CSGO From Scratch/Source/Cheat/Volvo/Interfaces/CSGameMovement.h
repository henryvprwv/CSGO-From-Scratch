#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CMoveData.h>

class CSGameMovement
{
public:
	void ProcessMovement(CEntity* pPlayer, CMoveData* pMove)
	{
		return GetMemory()->Call<void>(this, 1, pPlayer, pMove);
	}
	
	void Reset()
	{
		return GetMemory()->Call<void>(this, 2);
	}

	void StartTrackPredictionErrors(CEntity* pPlayer)
	{
		return GetMemory()->Call<void>(this, 3, pPlayer);
	}

	void FinishTrackPredictionErrors(CEntity* pPlayer)
	{
		return GetMemory()->Call<void>(this, 4, pPlayer);
	}

	//virtual void	ProcessMovement(CEntity* pPlayer, CMoveData* pMove) = 0;
	//virtual void	Reset(void) = 0;
	//virtual void	StartTrackPredictionErrors(CEntity* pPlayer) = 0;
	//virtual void	FinishTrackPredictionErrors(CEntity* pPlayer) = 0;
};