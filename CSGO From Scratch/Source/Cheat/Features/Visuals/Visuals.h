#pragma once

class Visuals
{
public:
	void OnPaintTraverse();
private:
	void ESP();
	void BombInfo();
};

Visuals* GetVisuals();