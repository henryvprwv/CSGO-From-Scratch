#pragma once

#include <vector>
#include <Volvo/Classes/Vector.h>

class IGameEvent;
class CViewSetup;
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
	void OnOverrideView(CViewSetup* ViewSetup);
	void OnPaintTraverse();
	void OnCreateMove(CUserCmd* Cmd);
private:
	void HealthShotHitmarker(IGameEvent* Event);
	void BulletTracers(IGameEvent* Event);
	void DrawBulletTracers();
	void ThirdPerson(CViewSetup* ViewSetup);
	void RevealRadar();
	void HideRecoil(CViewSetup* ViewSetup);

	std::vector<BulletRec> VecBulletTracers;
};

Misc* GetMisc();