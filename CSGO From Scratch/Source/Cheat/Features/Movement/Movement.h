#pragma once

class CUserCmd;

#include <Core/Interfaces/Interfaces.h>

class Movement
{
public:
	void OnCreateMove(CUserCmd* Cmd);
	void OnCMPrePrediction(CUserCmd* Cmd);
	void QuickStop(CUserCmd* Cmd, bool ShouldStopNow);

private:
	void BunnyHop(CUserCmd* Cmd);
	void FastLadder(CUserCmd* Cmd);
	void EdgeJump(CUserCmd* Cmd);
	void LadderBounce(CUserCmd* Cmd);
	void CrouchBug(CUserCmd* Cmd);
};

Movement* GetMovement();