#pragma once

#include <vector>
#include <Volvo/Classes/Vector.h>

class IGameEvent;
class CViewSetup;

struct BulletRec
{
	Vector ImpactPos, EyePos;
	float ImpactTime;
};

class Misc
{
public:
	void OnFireGameEvent(IGameEvent* Event);
	void OnOverrideView(CViewSetup* ViewSetup);
	void DrawBulletTracers();
private:
	void HealthShotHitmarker(IGameEvent* Event);
	void BulletTracers(IGameEvent* Event);
	void ThirdPerson(CViewSetup* ViewSetup);

	std::vector<BulletRec> VecBulletTracers;
};

Misc* GetMisc();