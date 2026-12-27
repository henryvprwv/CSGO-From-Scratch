#include "View.h"

#include <Features/Thirdperson/Thirdperson.h>
#include <Features/Visuals/FovChanger.h>
#include <Features/Visuals/Weather.h>
#include <Features/Movement/FakeDuck.h>
#include <Volvo/Classes/CViewSetup.h>

void __fastcall OverrideViewHook(void* This, void* Edx, CViewSetup* Setup)
{
	GetThirdperson()->OnOverrideView();
	const float CalcViewZ = Setup ? Setup->origin.Z : 0.f;   // the eye CalcView gave
	OverrideViewOriginal(This, Setup);
	GetFakeDuck()->OnOverrideView(Setup, CalcViewZ);
	// after the original, before CViewRender::SetUpView derives fovViewmodel from view.fov
	GetFovChanger()->OnOverrideView(Setup);
	GetWeather()->OnView(Setup);
}
