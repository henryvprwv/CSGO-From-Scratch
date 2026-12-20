#pragma once

class CUserCmd;

#include <Core/Interfaces/Interfaces.h>

class Movement
{
public:
	void OnCreateMove(CUserCmd* Cmd);
	void QuickStop(CUserCmd* Cmd, bool ShouldStopNow);
	void SlowWalk(CUserCmd* Cmd, float SpeedScale = 1.f);   // SpeedScale: fraction of the accurate speed   // ragebot auto stop: stay just under the accurate speed

private:
	void BunnyHop(CUserCmd* Cmd);
	void AutoStrafe(CUserCmd* Cmd);
	void FastLadder(CUserCmd* Cmd);
	void EdgeJump(CUserCmd* Cmd);
	void LadderBounce(CUserCmd* Cmd);
};

Movement* GetMovement();