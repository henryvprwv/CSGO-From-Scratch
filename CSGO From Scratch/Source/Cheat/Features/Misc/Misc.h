#pragma once

#include <vector>
#include <Volvo/Classes/Vector.h>

class IGameEvent;
class CUserCmd;

struct BulletRec
{
	Vector ImpactPos, EyePos;
	float ImpactTime;
};

class Misc
{
public:
	void OnFireGameEvent(IGameEvent* Event);
	void DrawBulletTracers();
	void GrenadePrediction(CUserCmd* Cmd);

	// round_start: freeze time begins (and autobuy); round_freeze_end: it's over
	void OnRoundEvent(IGameEvent* Event);
	// freeze time at the start of a round (false after injecting mid-round)
	bool IsFreezeTime() const { return FreezeTime; }
private:
	void AutoBuy();
	bool FreezeTime = false;

	void HealthShotHitmarker(IGameEvent* Event);
	void BulletTracers(IGameEvent* Event);

	std::vector<BulletRec> VecBulletTracers;
};

Misc* GetMisc();