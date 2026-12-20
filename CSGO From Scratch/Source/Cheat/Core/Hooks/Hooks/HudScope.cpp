#include "HudScope.h"

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>

void __fastcall HudScopePaintHook(void* This, void* Edx)
{
	if (Keybinds::IsOn(GetConfig()->Removals.Scope, GetConfig()->Removals.ScopeBind)) return;
	HudScopePaintOriginal(This);
}
