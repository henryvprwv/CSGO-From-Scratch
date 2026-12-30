#include "CalcViewModelView.h"

#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/Vector.h>
#include <Core/Interfaces/Interfaces.h>

void __fastcall CalcVMVHook(void* This, void* EDX, CEntity* Owner, Vector& EyePosition, Vector& EyeAngles)
{
	// 		QAngle recoilAngle = pCSPlayer->GetAimPunchAngle() * viewmodel_recoil.GetFloat() * VIEWMODEL_RECOIL_SCALE_MAGIC;
	Vector RecoilAngle = Owner->GetAimPunch() * GetInterfaces()->ConVar->FindVar("viewmodel_recoil")->GetFloat() * 0.325f * 2;
	 
	auto NewEyeAngles = EyeAngles - RecoilAngle;

	return CalcVMVHookOriginal(This, Owner, EyePosition, NewEyeAngles);
}
