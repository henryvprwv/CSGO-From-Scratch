#include "Aim.h"

#include <Windows.h>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Features/Movement/Movement.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Features/Aim/Backtrack.h>

Aim* GetAim()
{
	static Aim GAim{};
	return &GAim;
}

void Aim::OnCreateMove(CUserCmd* Cmd)
{
	const auto& Settings = GetConfig()->Aim;

	if (Keybinds::IsOn(Settings.TriggerBot)) this->TriggerBot(Cmd);
	if (Settings.RecoilControl) this->RecoilControl(Cmd);
}

void Aim::TriggerBot(CUserCmd* Cmd)
{
	const auto& Settings = GetConfig()->Aim.TriggerBot;


	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	auto Weapon = pLocal->GetActiveWeapon();
	if (!Weapon) return;

	auto EyePos = pLocal->GetEyePosition();

	switch (Weapon->GetWeaponType())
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

	if (!Weapon->GetClip()) return;

	// the bullet leaves along view angles + aim punch * weapon_recoil_scale (2)
	Vector Forward;
	Vector::AngleVectors(Cmd->ViewAngles + pLocal->GetAimPunch() * 2.f, &Forward, nullptr, nullptr);
	Vector End = EyePos + Forward * 5000.f;

	Ray TraceRay;
	TraceRay.Init(EyePos, End);
	CTraceFilter Filter{ pLocal };
	CGameTrace Trace;

	GetInterfaces()->Trace->TraceRay(TraceRay, MASK_SHOT, &Filter, &Trace);
	const bool HitNow = Trace.HitGroup != 0 && Trace.HitGroup != HITGROUP_GEAR && Trace.Ent && !Trace.Ent->Immune()
		&& Trace.Ent->GetTeam() != pLocal->GetTeam();

	// nothing where the enemies are now: try where they were (backtrack records)
	int BacktrackTick = 0;
	if (!HitNow && !GetBacktrack()->TraceRecords(EyePos, Forward, 8192.f, BacktrackTick)) return;

	if (Settings.AutoStop && pLocal->GetSpeed() > 15.f)
	{
		GetMovement()->QuickStop(Cmd, true);
		return;
	}

	if (Settings.AutoScope && Weapon->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE && !pLocal->IsScoped())
	{
		Cmd->Buttons |= IN_ATTACK2;
		return;
	}

	if (BacktrackTick)
		Cmd->TickCount = BacktrackTick;

	Cmd->Buttons |= IN_ATTACK;
}

void Aim::RecoilControl(CUserCmd* Cmd)
{
	// only while shooting: the punch is what moves the bullets away from the crosshair
	if (!(Cmd->Buttons & IN_ATTACK)) return;

	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	// the server adds aim punch * weapon_recoil_scale (2) to the command's angles
	auto FixedAngles = Cmd->ViewAngles - pLocal->GetAimPunch() * 2.f;
	FixedAngles.Clamp();

	Cmd->ViewAngles = FixedAngles;
	//GetInterfaces()->Engine->SetViewAngles(FixedAngles);
}