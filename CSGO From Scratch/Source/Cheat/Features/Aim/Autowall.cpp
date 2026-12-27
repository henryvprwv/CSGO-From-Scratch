#include "Autowall.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CClientClass.h>
#include <Volvo/Classes/WeaponInfo.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Utility/Math/Geometry.h>

namespace
{
	constexpr unsigned int CS_MASK_SHOOT = MASK_SOLID | CONTENTS_DEBRIS;
	constexpr unsigned int ShotMask = CS_MASK_SHOOT | CONTENTS_HITBOX;
	constexpr float MaxPenetrationDistance = 90.f;   // MAX_PENETRATION_DISTANCE: thickest wall the exit search looks through
	constexpr int MaxPenetrations = 4;               // kMaxNumPenetrationsSupported

	// players never stop the simulated bullet: the target may be a record from the past,
	// and anyone else in the way is not worth guessing about
	class NoPlayersFilter : public ITraceFilter
	{
	public:
		bool ShouldHitEntity(CEntity* Entity, int) override
		{
			if (!Entity) return false;
			const int Index = Entity->GetIndex();
			return Index < 1 || Index > GetInterfaces()->GlobalVars->MaxClients;
		}
		TraceType_t GetTraceType() const override { return TRACE_EVERYTHING; }
	};

	// ICvar::FindVar = 15, ConVar::GetFloat = 12. FindVar walks every cvar, so look it up once.
	class CachedCvar
	{
	public:
		explicit CachedCvar(const char* Name) : Name(Name) {}

		float Get(float Fallback)
		{
			if (!Searched)
			{
				Var = GetMemory()->Call<void*>(GetInterfaces()->ConVar, 15, Name);
				Searched = true;
			}
			return Var ? GetMemory()->Call<float>(Var, 12) : Fallback;
		}

	private:
		const char* Name;
		void* Var = nullptr;
		bool Searched = false;
	};

	// GetBulletTypeParameters' flPenetrationDistance: past this the bullet goes through nothing.
	// It is per ammo type in the source; the weapon type is close enough for the common guns
	// (9mm/.45 pistols and SMGs 500-800, 5.56 rifles 4000, 7.62 scout 5000, .338 AWP 8000).
	float PenetrationDistance(int WeaponType)
	{
		switch (WeaponType)
		{
		case WEAPONTYPE_PISTOL:        return 800.f;
		case WEAPONTYPE_SUBMACHINEGUN: return 800.f;
		case WEAPONTYPE_RIFLE:         return 4000.f;
		case WEAPONTYPE_SNIPER_RIFLE:  return 5000.f;
		case WEAPONTYPE_MACHINEGUN:    return 4000.f;
		default:                       return 0.f;   // buckshot, taser: no penetration
		}
	}

	// IsBreakableEntity, roughly: glass panes and breakable props
	bool IsBreakable(CEntity* Entity)
	{
		if (!Entity || Entity->GetIndex() == 0) return false;

		auto Class = Entity->GetClientClass();
		if (!Class || !Class->NetworkName) return false;

		return !std::strcmp(Class->NetworkName, "CBreakableSurface") || !std::strcmp(Class->NetworkName, "CBreakableProp")
			|| !std::strcmp(Class->NetworkName, "CBaseDoor") || !std::strcmp(Class->NetworkName, "CFuncBrush");
	}

	// TraceToExit (cs_player_shared.cpp): steps through the wall 4 units at a time until it is out,
	// then traces back to find the exit surface
	bool TraceToExit(const Vector& Start, const Vector& Dir, Vector& End, CGameTrace& Enter, CGameTrace& Exit)
	{
		auto Trace = GetInterfaces()->Trace;
		constexpr float Step = 4.f;

		NoPlayersFilter Filter;
		float Distance = 0.f;
		int StartContents = 0;

		while (Distance <= MaxPenetrationDistance)
		{
			Distance += Step;
			End = Start + Dir * Distance;
			const Vector TraceEnd = End - Dir * Step;

			const int Contents = Trace->GetPointContents(End, ShotMask);
			if (StartContents == 0) StartContents = Contents;

			if ((Contents & CS_MASK_SHOOT) == 0 || ((Contents & CONTENTS_HITBOX) && StartContents != Contents))
			{
				Ray R;
				R.Init(End, TraceEnd);
				Trace->TraceRay(R, ShotMask, &Filter, &Exit);

				if (Exit.DidHit() && !Exit.StartSolid)
				{
					const bool StartNodraw = (Enter.Surface.Flags & SURF_NODRAW) != 0;
					const bool ExitNodraw = (Exit.Surface.Flags & SURF_NODRAW) != 0;

					// breakable with a nodraw back face
					if (ExitNodraw && IsBreakable(Exit.Ent) && IsBreakable(Enter.Ent))
					{
						End = Exit.EndPos;
						return true;
					}

					// a nodraw exit only counts if the entrance was nodraw too
					if (!ExitNodraw || StartNodraw)
					{
						if (Geometry::Dot(Dir, Exit.Plane.Normal) <= 1.f)
						{
							End = End - Dir * (Step * Exit.Fraction);
							return true;
						}
					}
				}
				else if (Enter.DidHitNonWorldEntity() && IsBreakable(Enter.Ent))
				{
					// no exit found in a breakable: assume it breaks
					Exit.EndPos = Start + Dir;
					Exit.Surface = Enter.Surface;
					return true;
				}
			}
		}

		return false;
	}
}

float Autowall::ScaleDamage(float Damage, int HitGroup, CEntity* Target, const CCSWeaponInfo* Info)
{
	static CachedCvar HeadshotOnly("mp_damage_headshot_only");
	static CachedCvar CTHead("mp_damage_scale_ct_head"), CTBody("mp_damage_scale_ct_body");
	static CachedCvar THead("mp_damage_scale_t_head"), TBody("mp_damage_scale_t_body");

	if (HeadshotOnly.Get(0.f) != 0.f && HitGroup != HITGROUP_HEAD) return 0.f;

	const bool IsCT = Target->GetTeam() == 3;
	const float HeadScale = IsCT ? CTHead.Get(1.f) : THead.Get(1.f);
	const float BodyScale = IsCT ? CTBody.Get(1.f) : TBody.Get(1.f);

	// CCSPlayer::TraceAttack
	switch (HitGroup)
	{
	case HITGROUP_HEAD:     Damage *= 4.f * HeadScale; break;
	case HITGROUP_CHEST:
	case HITGROUP_NECK:
	case HITGROUP_LEFTARM:
	case HITGROUP_RIGHTARM: Damage *= BodyScale; break;
	case HITGROUP_STOMACH:  Damage *= 1.25f * BodyScale; break;
	case HITGROUP_LEFTLEG:
	case HITGROUP_RIGHTLEG: Damage *= 0.75f * BodyScale; break;
	default: break;
	}

	// CCSPlayer::IsArmored + OnTakeDamage
	const int Armor = Target->GetArmor();
	if (Armor <= 0) return Damage;

	const bool Heavy = Target->HasHeavyArmor();
	bool Armored = Heavy;
	switch (HitGroup)
	{
	case HITGROUP_GENERIC:
	case HITGROUP_CHEST:
	case HITGROUP_NECK:
	case HITGROUP_STOMACH:
	case HITGROUP_LEFTARM:
	case HITGROUP_RIGHTARM: Armored = true; break;
	case HITGROUP_HEAD:     Armored = Armored || Target->HasHelmet(); break;
	default: break;
	}
	if (!Armored) return Damage;

	constexpr float ArmorBonus = 0.5f;
	float ArmorRatio = 0.5f * Info->ArmorRatio;
	if (Heavy) ArmorRatio *= 0.2f;

	float ToHealth = Damage * ArmorRatio;
	const float ToArmor = (Damage - ToHealth) * ArmorBonus;

	// not enough armor to soak its share: the rest goes to health
	if (ToArmor > static_cast<float>(Armor))
		ToHealth = Damage - Armor / ArmorBonus;

	return ToHealth;
}

Autowall::Result Autowall::Simulate(CEntity* Local, const CCSWeaponInfo* Info, int WeaponType,
	const Vector& Start, const Vector& Point, CEntity* Target, int HitGroup, bool AllowPenetration, float MinWallDamage)
{
	Result Out;
	if (!Info || !Target) return Out;

	auto I = GetInterfaces();

	Vector Dir = Geometry::Normalized(Point - Start);
	if (Dir.IsZero()) return Out;

	const float Range = Info->Range;
	const float PenDistance = PenetrationDistance(WeaponType);
	const float Penetration = Info->Penetration;    // flPenetrationPower with sv_penetration_type 1

	float Damage = static_cast<float>(Info->Damage);
	float CurrentDistance = 0.f;
	int PenCount = MaxPenetrations;
	Vector Src = Start;

	NoPlayersFilter Filter;

	while (Damage > 0.f)
	{
		// what is left of the way to the point, along the bullet
		const float ToPoint = Geometry::Dot(Point - Src, Dir);
		if (ToPoint <= 0.f) return Out;                          // the point is inside the last wall
		if (CurrentDistance + ToPoint > Range) return Out;       // out of range

		CGameTrace Enter;
		{
			Ray R;
			R.Init(Src, Src + Dir * ToPoint);
			I->Trace->TraceRay(R, ShotMask, &Filter, &Enter);
		}

		// damage falls off with the whole distance flown, every time something is hit
		CurrentDistance += Enter.Fraction * ToPoint;
		Damage *= std::pow(Info->RangeModifier, CurrentDistance / 500.f);

		// nothing in the way: the bullet reaches the target
		if (Enter.Fraction >= 1.f)
		{
			Out.Damage = ScaleDamage(Damage, HitGroup, Target, Info);
			Out.Penetrations = MaxPenetrations - PenCount;
			return Out;
		}
		if (!AllowPenetration || Penetration <= 0.f || PenCount <= 0) return Out;

		// ---- material at the entrance ----
		const SurfaceData* EnterSurface = I->PhysicsProps->GetSurfaceData(Enter.Surface.SurfaceProps);
		if (!EnterSurface) return Out;

		const int EnterMaterial = EnterSurface->Material;
		float PenModifier = EnterSurface->PenetrationModifier;
		float DamageModifier = EnterSurface->DamageModifier;
		const bool HitGrate = (Enter.Contents & CONTENTS_GRATE) != 0;

		// too far, or a material bullets don't go through
		if ((CurrentDistance > PenDistance && Penetration > 0.f) || PenModifier < 0.1f)
			PenCount = 0;

		// ---- HandleBulletPenetration ----
		const bool IsNodraw = (Enter.Surface.Flags & SURF_NODRAW) != 0;
		const bool SoftEntrance = HitGrate || IsNodraw || EnterMaterial == CHAR_TEX_GLASS || EnterMaterial == CHAR_TEX_GRATE;

		if (PenCount <= 0) return Out;

		// Every remaining wall and range falloff can only lower this damage.
		if (MinWallDamage > 1.f && Info->RangeModifier <= 1.f
			&& ScaleDamage(Damage, HitGroup, Target, Info) < MinWallDamage) return Out;

		Vector ExitEnd;
		CGameTrace Exit;
		if (!TraceToExit(Enter.EndPos, Dir, ExitEnd, Enter, Exit))
			return Out;

		const SurfaceData* ExitSurface = I->PhysicsProps->GetSurfaceData(Exit.Surface.SurfaceProps);
		if (!ExitSurface) return Out;

		const int ExitMaterial = ExitSurface->Material;

		float DamageLostPercent = 0.16f;
		if (SoftEntrance)
		{
			if (EnterMaterial == CHAR_TEX_GLASS || EnterMaterial == CHAR_TEX_GRATE)
			{
				PenModifier = 3.f;
				DamageLostPercent = 0.05f;
			}
			else
				PenModifier = 1.f;

			DamageModifier = 0.99f;
		}
		else
		{
			// average of entrance and exit
			PenModifier = (PenModifier + ExitSurface->PenetrationModifier) * 0.5f;
			DamageModifier = (DamageModifier + ExitSurface->DamageModifier) * 0.5f;
		}
		(void)DamageModifier;   // the new penetration method doesn't use it past this point

		// hollow crates and plastic
		if (EnterMaterial == ExitMaterial)
		{
			if (ExitMaterial == CHAR_TEX_WOOD || ExitMaterial == CHAR_TEX_CARDBOARD)
				PenModifier = 3.f;
			else if (ExitMaterial == CHAR_TEX_PLASTIC)
				PenModifier = 2.f;
		}

		const float Thickness = Geometry::Length(Exit.EndPos - Enter.EndPos);
		const float PenMod = std::max(0.f, 1.f / PenModifier);
		const float ImpactLoss = Damage * DamageLostPercent + std::max(0.f, (3.f / Penetration) * 1.25f) * (PenMod * 3.f);
		const float ThicknessLoss = (PenMod * Thickness * Thickness) / 24.f;

		Damage -= std::max(0.f, ImpactLoss + ThicknessLoss);
		if (Damage < 1.f) return Out;

		// carry on from the far side of the wall
		Src = Exit.EndPos;
		--PenCount;
	}

	return Out;
}
