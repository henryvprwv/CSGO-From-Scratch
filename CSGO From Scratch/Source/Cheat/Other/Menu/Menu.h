#pragma once

class Menu
{
public:
	void OnRender();
	bool IsOpen = true;
};

Menu* GetMenu();