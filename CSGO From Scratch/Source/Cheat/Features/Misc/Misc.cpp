#include "Misc.h"
#include <string>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CViewSetup.h>

Misc* GetMisc()
{
	static Misc GMisc{};
	return &GMisc;
}

void Misc::OnFireGameEvent(IGameEvent* Event)
{
	if (!strcmp(Event->GetName(), "player_death"))
		this->HealthShotHitmarker(Event);

	this->BulletTracers(Event);
}

void Misc::OnOverrideView(CViewSetup* ViewSetup)
{
	this->ThirdPerson(ViewSetup);
}

void Misc::HealthShotHitmarker(IGameEvent* Event)
{
	if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("attacker")) == GetInterfaces()->Engine->GetLocalPlayer())
		CEntity::GetLocalPlayer()->HealthShotExpTime() = GetInterfaces()->GlobalVars->CurrentTime + 1.f;
}

void Misc::BulletTracers(IGameEvent* Event)
{
	static Vector ImpactPos;
	static float ImpactTime;
	static Vector EyePos;

	if (!strcmp(Event->GetName(), "bullet_impact"))
	{
		if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("userid")) != GetInterfaces()->Engine->GetLocalPlayer()) return;
		ImpactPos.X = Event->GetFloat("x");
		ImpactPos.Y = Event->GetFloat("y");
		ImpactPos.Z = Event->GetFloat("z");
		ImpactTime = GetInterfaces()->GlobalVars->CurrentTime;
		EyePos = CEntity::GetLocalPlayer()->GetEyePosition();
	}

	if (!strcmp(Event->GetName(), "player_death"))
	{
		if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("attacker")) != GetInterfaces()->Engine->GetLocalPlayer()) return;
		VecBulletTracers.push_back({ ImpactPos, EyePos, ImpactTime });
	}

}

void Misc::DrawBulletTracers()
{
	if (VecBulletTracers.empty()) return;

	float CurrentTime = GetInterfaces()->GlobalVars->CurrentTime;

	std::erase_if(VecBulletTracers, [CurrentTime](const auto& Impact) {return Impact.ImpactTime + 2.f < CurrentTime;});

	for (auto Impact : VecBulletTracers)
	{
		Vector EyeScreenPos;
		GetInterfaces()->DebugOverlay->ScreenPosition(Impact.EyePos, EyeScreenPos);

		Vector ImpactScreenPos;
		GetInterfaces()->DebugOverlay->ScreenPosition(Impact.ImpactPos, ImpactScreenPos);

		GetInterfaces()->Surface->DrawSetColor(255, 255, 255, 255);

		GetInterfaces()->Surface->DrawLine(EyeScreenPos.X, EyeScreenPos.Y, ImpactScreenPos.X, ImpactScreenPos.Y);
	}
}

void Misc::ThirdPerson(CViewSetup* ViewSetup)
{
	auto pLocal = CEntity::GetLocalPlayer();

	Vector Forward;
	Vector::AngleVectors(ViewSetup->angles, &Forward);

	Vector EndPos = ViewSetup->origin - Forward * 100;

	Ray TraceRay;
	TraceRay.Init(pLocal->GetEyePosition(), EndPos);
	CTraceFilter Filter{ pLocal };
	CGameTrace Trace;

	GetInterfaces()->Trace->TraceRay(TraceRay, MASK_VISIBLE, &Filter, &Trace);

	EndPos = Trace.EndPos;

	ViewSetup->origin = EndPos;
}