#pragma once

#include <Volvo/Classes/CUserCmd.h>

class Visuals
{
public:
	void OnPaintTraverse();
	void OnCreateMove(CUserCmd* Cmd);

private:
	void ESP();
	void BombInfo();
	void DrawImpactPos();
};

Visuals* GetVisuals();
