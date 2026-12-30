#include "Aim.h"

#include <Windows.h>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Features/Movement/Movement.h>

Aim* GetAim()
{
	static Aim GAim{};
	return &GAim;
}

void Aim::OnCreateMove(CUserCmd* Cmd)
{
	this->TriggerBot(Cmd);
	this->RecoilControl(Cmd);
}

void Aim::TriggerBot(CUserCmd* Cmd)
{
	if (!(GetAsyncKeyState(VK_XBUTTON1) & 0x8000)) return;

	auto pLocal = CEntity::GetLocalPlayer();

	auto EyePos = pLocal->GetEyePosition();

	switch (pLocal->GetActiveWeapon()->GetWeaponType())
	{
		case WEAPONTYPE_PISTOL:
		case WEAPONTYPE_SUBMACHINEGUN:
		case WEAPONTYPE_RIFLE:
		case WEAPONTYPE_SHOTGUN:
		case WEAPONTYPE_SNIPER_RIFLE:
		case WEAPONTYPE_MACHINEGUN:
			break;
		default:
			return;
	}

	if (!pLocal->GetActiveWeapon()->GetClip()) return;

	Vector Forward;
	Vector::AngleVectors(Cmd->ViewAngles + pLocal->GetAimPunch(), &Forward);
	Vector End = EyePos + Forward * 5000.f;

	Ray TraceRay;
	TraceRay.Init(EyePos, End);
	CTraceFilter Filter{ pLocal };
	CGameTrace Trace;

	GetInterfaces()->Trace->TraceRay(TraceRay, MASK_SHOT, &Filter, &Trace);
	if (Trace.HitGroup == 0 || Trace.HitGroup == HITGROUP_GEAR || Trace.Ent->Immune()) return;

	if (pLocal->GetSpeed() > 15.f)
	{
		GetMovement()->QuickStop(Cmd, true);
		return;
	}

	if (pLocal->GetActiveWeapon()->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE && !pLocal->IsScoped())
	{
		Cmd->Buttons |= IN_ATTACK2;
		return;
	}

	Cmd->Buttons |= IN_ATTACK;
}

void Aim::RecoilControl(CUserCmd* Cmd)
{
	auto pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetActiveWeapon()->GetWeaponType() != WEAPONTYPE_SNIPER_RIFLE || pLocal->GetActiveWeapon()->GetWeaponType() != WEAPONTYPE_SHOTGUN) return;

	auto FixedAngles = Cmd->ViewAngles - pLocal->GetAimPunch();
	FixedAngles.Clamp();

	Cmd->ViewAngles = FixedAngles;
	//GetInterfaces()->Engine->SetViewAngles(FixedAngles);
}