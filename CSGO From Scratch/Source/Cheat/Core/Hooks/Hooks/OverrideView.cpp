#include "OverrideView.h"
#include <Core/Interfaces/Interfaces.h>
#include <Core/Cheat Manager/Cheat Manager.h>

void __stdcall OverrideViewHook(CViewSetup* ViewSetup)
{
	OverrideViewOriginal(GetInterfaces()->ClientModeS, ViewSetup);
	GetCheatManager()->OnOverrideView(ViewSetup);
}
