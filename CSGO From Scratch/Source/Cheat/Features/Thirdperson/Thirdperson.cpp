#include "Thirdperson.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IInput.h>
#include <Volvo/Interfaces/IEngineTrace.h>

Thirdperson* GetThirdperson()
{
	static Thirdperson GThirdperson{};
	return &GThirdperson;
}

// The switch is animated: Blend goes 0 -> 1 when thirdperson turns on (the camera slides back from
// your eyes) and 1 -> 0 when it turns off (it slides in, and the game's first person takes over once it
// is close to your head). Dead / not in game: off at once.
void Thirdperson::OnOverrideView()
{
	auto I = GetInterfaces();
	if (!I->Input) return;

	const auto& S = GetConfig()->Thirdperson;
	auto Local = CEntity::GetLocalPlayer();
	const bool Alive = I->Engine->IsInGame() && Local && Local->IsAlive();
	const bool Want = Alive && Keybinds::IsOn(S);

	if (!Alive)
	{
		if (Active) I->Input->CameraInThirdPerson = false;
		Active = false;
		Blend = 0.f;
		return;
	}

	// ~0.08 s each way, eased
	constexpr float Speed = 12.f;
	const float Dt = std::clamp(I->GlobalVars->AbsFrameTime, 0.f, 0.1f);
	Blend = std::clamp(Blend + (Want ? Dt : -Dt) * Speed, 0.f, 1.f);

	// close to the head on the way in: hand over to first person (the model would fill the screen)
	if (!Want && Blend < 0.08f) Blend = 0.f;

	if (Blend <= 0.f)
	{
		// only switch off what we switched on, so the game's own "thirdperson" command still works
		if (Active) I->Input->CameraInThirdPerson = false;
		Active = false;
		return;
	}

	const float Eased = Blend * Blend * (3.f - 2.f * Blend);   // smoothstep

	// pull the camera in when a wall is between it and the player
	const Vector View = I->Engine->GetViewAngles();
	Vector Forward;
	Vector::AngleVectors(View, &Forward);

	const Vector Eye = Local->GetEyePosition();
	const Vector Wanted = Eye - Forward * S.Distance;

	Ray TraceRay;
	TraceRay.Init(Eye, Wanted, { -10.f, -10.f, -10.f }, { 10.f, 10.f, 10.f });
	CTraceFilter Filter{ Local };
	CGameTrace Trace;
	I->Trace->TraceRay(TraceRay, MASK_SOLID & ~CONTENTS_MONSTER, &Filter, &Trace);

	const float Distance = std::max(S.Distance * Trace.Fraction, 10.f) * Eased;

	I->Input->CameraInThirdPerson = true;
	I->Input->CameraOffset = { View.X, View.Y, Distance };
	Active = true;
}
