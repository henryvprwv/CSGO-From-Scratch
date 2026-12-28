#include "Misc.h"
#include <string>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CViewSetup.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Other/Config/Config.h>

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
	this->HideRecoil(ViewSetup);
}

void Misc::OnPaintTraverse()
{
	this->DrawBulletTracers();
}

void Misc::OnCreateMove(CUserCmd* Cmd)
{
	this->RevealRadar();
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
		if (GetInterfaces()->DebugOverlay->ScreenPosition(Impact.EyePos, EyeScreenPos)) continue;

		Vector ImpactScreenPos;
		if (GetInterfaces()->DebugOverlay->ScreenPosition(Impact.ImpactPos, ImpactScreenPos)) continue;

		GetInterfaces()->Surface->DrawSetColor(255, 255, 255, 255);

		GetInterfaces()->Surface->DrawLine(EyeScreenPos.X, EyeScreenPos.Y, ImpactScreenPos.X, ImpactScreenPos.Y);
	}
}

void Misc::ThirdPerson(CViewSetup* ViewSetup)
{
	if (Config::Misc::ThirdpersonEnabled)
	{
		GetInterfaces()->Input->CAM_ToThirdPerson();

		auto pLocal = CEntity::GetLocalPlayer();

		Vector Forward;
		Vector::AngleVectors(ViewSetup->angles, &Forward);
		
		Vector EndPos = pLocal->GetEyePosition() - Forward * GetInterfaces()->ConVar->FindVar("cam_idealdist")->GetInt();
		
		Ray TraceRay;
		TraceRay.Init(pLocal->GetEyePosition(), EndPos);
		CTraceFilter Filter{ pLocal };
		CGameTrace Trace;
		
		GetInterfaces()->Trace->TraceRay(TraceRay, MASK_VISIBLE, &Filter, &Trace);
		
		EndPos = Trace.EndPos;
		
		ViewSetup->origin = EndPos;
	}
	else
		GetInterfaces()->Input->CAM_ToFirstPerson();
}

void Misc::RevealRadar()
{
	for (int i = 1; i < 64; i++)
	{
		auto Entity = GetInterfaces()->EntityList->GetClientEntity(i);
		if (!Entity) continue; // i dont think any more checks are needed it just doesnt set spotted if its not happy

		Entity->IsSpotted() = true;
	}
}

void Misc::HideRecoil(CViewSetup* ViewSetup)
{
	ViewSetup->angles = ViewSetup->angles - CEntity::GetLocalPlayer()->GetAimPunch() / 2;
}
