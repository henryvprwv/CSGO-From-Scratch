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
	this->Aimbot(Cmd);
	this->RecoilControl(Cmd);
}

void Aim::TriggerBot(CUserCmd* Cmd)
{
	if (!(GetAsyncKeyState(VK_XBUTTON1) & 0x8000)) return;

	CEntity* pLocal = CEntity::GetLocalPlayer();

	Vector EyePos = pLocal->GetEyePosition();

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
	if (Trace.HitGroup == 0 || Trace.HitGroup == HITGROUP_GEAR || Trace.Ent->IsImmune()) return;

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
	CEntity* pLocal = CEntity::GetLocalPlayer();

	if (pLocal->GetActiveWeapon()->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE || pLocal->GetActiveWeapon()->GetWeaponType() == WEAPONTYPE_SHOTGUN) return;

	Vector FixedAngles = Cmd->ViewAngles - pLocal->GetAimPunch();
	FixedAngles.Clamp();

	Cmd->ViewAngles = FixedAngles;
	//GetInterfaces()->Engine->SetViewAngles(FixedAngles);
}

void Aim::Aimbot(CUserCmd* Cmd)
{
	if (!(Cmd->Buttons & IN_ATTACK)) return;

	CEntity* pLocal = CEntity::GetLocalPlayer();

	CEntity* ActiveWeapon = pLocal->GetActiveWeapon();

	switch (ActiveWeapon->GetWeaponType())
	{
	case WEAPONTYPE_KNIFE:
	case WEAPONTYPE_C4:
	case WEAPONTYPE_BREACHCHARGE:
	case WEAPONTYPE_TASER:
	case WEAPONTYPE_GRENADE:
		return;
	}

	if (!ActiveWeapon->GetClip() || ActiveWeapon->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE && !pLocal->IsScoped()) return;

	Vector AimAngle{};
	float ClosestFov = 30;

	for (int i = 1; i < 64; i++)
	{
		CEntity* Entity = GetInterfaces()->EntityList->GetClientEntity(i);
		if (!Entity || Entity->IsDormant() || Entity->GetTeam() == pLocal->GetTeam() || !Entity->IsAlive() || Entity->IsImmune()) continue;

		matrix3x4_t Bones[128];
		Entity->SetupBones(Bones, 128, GetInterfaces()->GlobalVars->CurrentTime);

		Vector EnemyHead = Bones[Entity->GetBone("head_0")].GetOrigin();

		Ray TraceRay;
		TraceRay.Init(pLocal->GetEyePosition(), EnemyHead);
		CTraceFilter Filter{ pLocal };
		CGameTrace Trace;
		GetInterfaces()->Trace->TraceRay(TraceRay, MASK_SHOT, &Filter, &Trace);

		if (Trace.DidHitWorld()) continue;

		Vector AngleToEnemy = (EnemyHead - pLocal->GetEyePosition()).ToAngle() - Cmd->ViewAngles;
		AngleToEnemy.Clamp();

		float Fov = std::hypot(AngleToEnemy.X,  AngleToEnemy.Y);
		if (Fov < ClosestFov)
		{
			ClosestFov = Fov;
			AimAngle = AngleToEnemy;
		}
	}

	Cmd->ViewAngles = Cmd->ViewAngles + AimAngle;
}
