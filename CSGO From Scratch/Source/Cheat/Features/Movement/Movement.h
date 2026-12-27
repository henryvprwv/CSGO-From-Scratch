#pragma once

class CUserCmd;
class CEntity;
struct Vector;

#include <Core/Interfaces/Interfaces.h>

class Movement
{
public:
	struct AirBrake
	{
		float Input;
		float StopTime;
	};

	void OnCreateMove(CUserCmd* Cmd);
	void QuickStop(CUserCmd* Cmd, bool ShouldStopNow);
	void AccuracyStop(CUserCmd* Cmd, const Vector& Velocity, CEntity& Weapon);
	void SlowWalk(CUserCmd* Cmd, const Vector& Velocity, CEntity& Weapon);
	std::optional<AirBrake> PlanAirStop(CEntity& Local, CEntity& Weapon, const Vector& Velocity) const;
	void AirStop(CUserCmd* Cmd, const Vector& Velocity, const AirBrake& Brake);

private:
	void BunnyHop(CUserCmd* Cmd);
	void AutoStrafe(CUserCmd* Cmd);
	void FastLadder(CUserCmd* Cmd);
	void EdgeJump(CUserCmd* Cmd);
	void LadderBounce(CUserCmd* Cmd);
};

Movement* GetMovement();
