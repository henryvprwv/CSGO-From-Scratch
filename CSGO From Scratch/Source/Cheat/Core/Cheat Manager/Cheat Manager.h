#pragma once

class CUserCmd;
class CViewSetup;

class CheatManager
{
public:
	bool OnInit();
	void OnShutdown();
	void OnCreateMove(CUserCmd* Cmd);
	void OnPaintTraverse(int VGUIPannel);
	void OnOverrideView(CViewSetup* ViewSetup);
};

CheatManager* GetCheatManager();