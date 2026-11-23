#pragma once

#include <vector>
#include <Volvo/Classes/Vector.h>

class IGameEvent;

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
private:
	void HealthShotHitmarker(IGameEvent* Event);
	void BulletTracers(IGameEvent* Event);

	std::vector<BulletRec> VecBulletTracers;
};

Misc* GetMisc();