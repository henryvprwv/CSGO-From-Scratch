#include "Misc.h"
#include <string>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CViewSetup.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Other/Config/Config.h>

#include <Features/Prediction/Prediction.h>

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

void Misc::OnCreateMove(CUserCmd* Cmd)
{
	this->RevealRadar();
	this->AutoPistol(Cmd);
	this->DefuseLock(Cmd);
}

void Misc::HealthShotHitmarker(IGameEvent* Event)
{
	if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("attacker")) == GetInterfaces()->Engine->GetLocalPlayer())
		CEntity::GetLocalPlayer()->HealthShotExpTime() = GetInterfaces()->GlobalVars->CurrentTime + 1.f;
}

void Misc::BulletTracers(IGameEvent* Event)
{
	static Vector ImpactPos;
	static Vector MuzzlePos;

	CEntity* Local = CEntity::GetLocalPlayer();

	if (!strcmp(Event->GetName(), "bullet_impact"))
	{
		if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("userid")) != GetInterfaces()->Engine->GetLocalPlayer()) return;

		if (!CEntity::GetLocalPlayer()->GetAttachment(MuzzlePos)) return;

		ImpactPos.X = Event->GetFloat("x");
		ImpactPos.Y = Event->GetFloat("y");
		ImpactPos.Z = Event->GetFloat("z");
	}

	if (!strcmp(Event->GetName(), "player_death"))
	{
		if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("attacker")) != GetInterfaces()->Engine->GetLocalPlayer()) return;
		if (std::string(Event->GetString("weapon")).contains("knife")) return;
		BeamInfo_t info;

		info.m_vecStart = MuzzlePos;
		info.m_vecEnd = ImpactPos;

		info.m_pszModelName = "sprites/physbeam.vmt";
		info.m_nModelIndex = -1;
		info.m_bRenderable = true;

		info.m_flHaloScale = 0.f;
		info.m_flLife = 2.f;
		info.m_flWidth = 2.f;
		info.m_flEndWidth = 0.1f;
		info.m_flFadeLength = 0.f;
		info.m_flAmplitude = 0.f;
		info.m_flBrightness = 255.f;
		info.m_flSpeed = -5.f;
		info.m_nStartFrame = 0;
		info.m_flFrameRate = 0.f;
		info.m_flRed = 255.f;
		info.m_flGreen = 255.f;
		info.m_flBlue = 255.f;

		if (Beam_t* beam = GetInterfaces()->Beams->CreateBeamPoints(info))
			GetInterfaces()->Beams->DrawBeam(beam);
	}
}

void Misc::ThirdPerson(CViewSetup* ViewSetup)
{
	if (Config::Misc::ThirdpersonEnabled)
	{
		GetInterfaces()->Input->CAM_ToThirdPerson();

		CEntity* pLocal = CEntity::GetLocalPlayer();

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
		CEntity* Entity = GetInterfaces()->EntityList->GetClientEntity(i);
		if (!Entity) continue; // i dont think any more checks are needed it just doesnt set spotted if its not happy

		Entity->IsSpotted() = true;
	}
}

void Misc::HideRecoil(CViewSetup* ViewSetup)
{
	if (Config::Misc::ThirdpersonEnabled) return;
	ViewSetup->angles = ViewSetup->angles - CEntity::GetLocalPlayer()->GetAimPunch() / 2;
}

void Misc::AutoPistol(CUserCmd* Cmd)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();

	CEntity* CurWeapon = pLocal->GetActiveWeapon();

	if (CurWeapon->GetWeaponType() != WEAPONTYPE_PISTOL || !(Cmd->Buttons & IN_ATTACK)) return;

	if (CurWeapon->NextPrimaryAttackTime() >= GetInterfaces()->GlobalVars->CurrentTime) Cmd->Buttons &= ~IN_ATTACK;
}

void Misc::DefuseLock(CUserCmd* Cmd)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();
	static Vector AngAtBomb;

	if (Cmd->Buttons & IN_ATTACK) return;

	if (!pLocal->IsDefusing() || !(Cmd->Buttons & IN_USE))
	{
		AngAtBomb = Cmd->ViewAngles;
		return;
	}

	Cmd->ViewAngles = AngAtBomb;
}
