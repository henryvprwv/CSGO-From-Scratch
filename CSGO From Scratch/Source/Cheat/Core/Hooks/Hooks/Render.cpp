#include "Render.h"

#include <Core/Menu/Menu.h>

HRESULT __stdcall PresentHook(IDirect3DDevice9* Device, const RECT* Source, const RECT* Dest, HWND Window, const RGNDATA* Dirty)
{
	GetMenu()->Render(Device);

	return PresentOriginal(Device, Source, Dest, Window, Dirty);
}

HRESULT __stdcall ResetHook(IDirect3DDevice9* Device, D3DPRESENT_PARAMETERS* Params)
{
	GetMenu()->OnResetBefore();

	const HRESULT Result = ResetOriginal(Device, Params);

	if (SUCCEEDED(Result))
		GetMenu()->OnResetAfter();

	return Result;
}

void __fastcall LockCursorHook(ISurface* This, void* Edx)
{
	if (GetMenu()->IsOpen())
	{
		// ISurface::UnlockCursor (66)
		GetMemory()->Call<void>(This, 66);
		return;
	}

	LockCursorOriginal(This);
}
