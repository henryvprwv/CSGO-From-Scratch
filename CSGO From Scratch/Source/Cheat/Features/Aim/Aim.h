#pragma once

class CUserCmd;

class Aim
{
public:
	void OnCreateMove(CUserCmd* Cmd);
private:
	void TriggerBot(CUserCmd* Cmd);
	void RecoilControl(CUserCmd* Cmd);
	void Aimbot(CUserCmd* Cmd);
};

Aim* GetAim();