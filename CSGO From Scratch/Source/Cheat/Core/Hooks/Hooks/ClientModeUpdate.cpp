#include "ClientModeUpdate.h"

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>

// With "No scope overlay" on, the scoped blur goes too: for the length of the call the player's fov
// reads as the default one (m_iFOV 0 = default, and no lerp from m_iFOVStart), so
// UpdatePostProcessingEffects doesn't pick a zoomed effect. Put back right after.
void __fastcall ClientModeUpdateHook(void* This, void* Edx)
{
	const auto& R = GetConfig()->Removals;
	auto I = GetInterfaces();
	CEntity* Local = nullptr;
	int SavedFov = 0, SavedStart = 0;

	if (Keybinds::IsOn(R.Scope, R.ScopeBind) && I->Engine->IsInGame())
	{
		Local = CEntity::GetLocalPlayer();
		if (Local && Local->IsAlive() && Local->IsScoped())
		{
			int Default = Local->DefaultFov();
			if (Default <= 0) Default = 90;

			SavedFov = Local->FovTarget();
			SavedStart = Local->FovStart();
			Local->FovTarget() = 0;
			Local->FovStart() = Default;
		}
		else
			Local = nullptr;
	}

	ClientModeUpdateOriginal(This);

	if (Local)
	{
		Local->FovTarget() = SavedFov;
		Local->FovStart() = SavedStart;
	}
}
