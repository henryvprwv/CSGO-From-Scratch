#pragma once

#include <d3d9.h>

#include <Core/Interfaces/Interfaces.h>

// IDirect3DDevice9::Present (17): once per frame, draws the menu
using PresentFn = HRESULT(__stdcall*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
inline PresentFn PresentOriginal = nullptr;
HRESULT __stdcall PresentHook(IDirect3DDevice9* Device, const RECT* Source, const RECT* Dest, HWND Window, const RGNDATA* Dirty);

// IDirect3DDevice9::Reset (16): ImGui's device objects must be rebuilt around it
using ResetFn = HRESULT(__stdcall*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
inline ResetFn ResetOriginal = nullptr;
HRESULT __stdcall ResetHook(IDirect3DDevice9* Device, D3DPRESENT_PARAMETERS* Params);

// ISurface::LockCursor (67): the game re-locks the cursor every frame; keep it free while the menu is open
using LockCursorFn = void(__thiscall*)(ISurface*);
inline LockCursorFn LockCursorOriginal = nullptr;
void __fastcall LockCursorHook(ISurface* This, void* Edx);
