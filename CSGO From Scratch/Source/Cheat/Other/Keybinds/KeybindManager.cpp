#include "KeybindManager.h"
#include <Other/Config/Config.h>
#include <Other/Menu/Menu.h>

#include <Windows.h>

// im gonna make a real keybind manager soonTM
// lwk not feeling that rn

KeybindManager* GetKeybindManager()
{
	static KeybindManager GKeybindManager;
	return &GKeybindManager;
}

void KeybindManager::OnCreateMove()
{
	this->Update();
}

void KeybindManager::Update()
{
	static bool Was = false;
	bool Down = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;

	if (Down && !Was)
		Config::Misc::ThirdpersonEnabled = !Config::Misc::ThirdpersonEnabled;

	Was = Down;

	static bool Was2 = false;
	bool Down2 = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;

	if (Down2 && !Was2)
		GetMenu()->IsOpen = !GetMenu()->IsOpen;

	Was2 = Down2;
}
