#pragma once

#include <vector>
#include <Volvo/Classes/Vector.h>

class IGameEvent;
class CViewSetup;
class CUserCmd;

class Misc
{
public:
	void OnFireGameEvent(IGameEvent* Event);
	void OnOverrideView(CViewSetup* ViewSetup);
	void OnCreateMove(CUserCmd* Cmd);
private:
	void HealthShotHitmarker(IGameEvent* Event);
	void BulletTracers(IGameEvent* Event);
	void ThirdPerson(CViewSetup* ViewSetup);
	void RevealRadar();
	void HideRecoil(CViewSetup* ViewSetup);
	void AutoPistol(CUserCmd* Cmd);
	void DefuseLock(CUserCmd* Cmd);
};

Misc* GetMisc();