#pragma once

#include <d3d9.h>

using EndScene = HRESULT(__stdcall*)(IDirect3DDevice9*);
inline EndScene EndSceneOriginal = nullptr;

HRESULT __stdcall EndSceneHook(IDirect3DDevice9* Device);