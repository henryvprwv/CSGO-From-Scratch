#include "OverrideView.h"
#include <Core/Interfaces/Interfaces.h>
#include <Core/Cheat Manager/Cheat Manager.h>

void __stdcall OverrideViewHook(CViewSetup* ViewSetup)
{
	GetCheatManager()->OnOverrideView(ViewSetup);

	return OverrideViewOriginal(GetInterfaces()->ClientModeS, ViewSetup);
}
