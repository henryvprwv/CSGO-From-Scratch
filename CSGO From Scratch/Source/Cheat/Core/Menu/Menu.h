#pragma once

#include <Windows.h>

struct IDirect3DDevice9;

// ImGui menu drawn from the IDirect3DDevice9::Present hook. INSERT toggles it.
class Menu
{
public:
	void Render(IDirect3DDevice9* Device);   // sets ImGui up on the first call
	void OnResetBefore();                    // device is about to be reset (alt-tab, resolution change)
	void OnResetAfter();
	void Shutdown();

	bool IsOpen() const { return Open; }

private:
	void Draw();
	static LRESULT CALLBACK WndProc(HWND Window, UINT Msg, WPARAM WParam, LPARAM LParam);

	bool Initialized = false;
	bool Open = false;
	HWND Window = nullptr;
	WNDPROC OriginalWndProc = nullptr;
};

Menu* GetMenu();
