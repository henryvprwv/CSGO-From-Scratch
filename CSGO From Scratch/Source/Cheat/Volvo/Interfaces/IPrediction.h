#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CMoveData.h>
#include <Volvo/Interfaces/IMoveHelper.h>

class IPrediction
{
public:
	void RunCommand(CEntity* player, CUserCmd* ucmd, IMoveHelper* moveHelper)
	{
		return GetMemory()->Call<void>(this, 19, player, ucmd, moveHelper);
	}

	void SetupMove(CEntity* player, CUserCmd* ucmd, IMoveHelper* pHelper, CMoveData* move)
	{
		return GetMemory()->Call<void>(this, 20, player, ucmd, pHelper, move);
	}

	void FinishMove(CEntity* player, CUserCmd* ucmd, CMoveData* move)
	{
		return GetMemory()->Call<void>(this, 21, player, ucmd, move);
	}
};