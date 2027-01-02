#pragma once

class CUserCmd;
class CViewSetup;
class CEntity;

class CheatManager
{
public:
	bool OnInit();
	void OnShutdown();
	void OnCreateMove(CUserCmd* Cmd);
	void OnCMPrePrediction(CUserCmd* Cmd, CEntity* pLocal);
	void OnPaintTraverse(int VGUIPannel);
	void OnOverrideView(CViewSetup* ViewSetup);
	void OnRender();
};

CheatManager* GetCheatManager();