#pragma once

enum KeybindMode
{
	HOLD,
	TOGGLE,
	ALWAYS
};

struct Keybind
{
	int Key = false;
	KeybindMode Mode = HOLD;
	bool Active;
};

class KeybindManager
{
public:
	void OnCreateMove();
private:
	void Update();
};

KeybindManager* GetKeybindManager();