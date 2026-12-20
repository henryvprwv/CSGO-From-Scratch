#include "NadeOutcome.h"

#include <algorithm>
#include <cmath>
#include <string_view>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CClientClass.h>
#include <Volvo/Interfaces/IEngineTrace.h>

namespace
{
	// items_game.txt "explosive_grenade" prefab (weapon_hegrenade)
	constexpr float HEDamage = 99.f;
	constexpr float HERadius = 350.f;
	constexpr float HEArmorRatio = 1.2f;

	// CCSPlayer::OnTakeDamage
	constexpr float ArmorRatioBase = 0.5f;
	constexpr float ArmorBonus = 0.5f;

	// nav.h, used by GetAmountOfEntityVisible
	constexpr float HumanHeight = 71.f;
	constexpr float HalfHumanWidth = 16.f;

	// RadiusFlash / sv_flashbang_strength default
	constexpr float FlashRadius = 3000.f;
	constexpr float FlashStrength = 3.55f;

	// inferno.cpp
	constexpr float InfernoFireRadius = 60.f;
	constexpr float SmokeRadius = 166.f;           // CONSTANT_UNITS_SMOKEGRENADERADIUS
	constexpr float SmokeAffectingZ = 120.f;
	constexpr float SmokeXYTop = 100.f;
	constexpr float SmokeXYEquator = 150.f;
	constexpr float SmokeXYBottom = 128.f;
	constexpr int   MaxFires = 100;

	// public/const.h collision groups the flash trace skips
	constexpr int GroupWeapon = 11;
	constexpr int GroupProjectile = 13;

	float Dot(const Vector& A, const Vector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	float Length(const Vector& V) { return std::sqrt(V.LengthSqr()); }

	float RemapValClamped(float Val, float A, float B, float C, float D)
	{
		if (A == B) return Val >= B ? D : C;
		const float T = std::clamp((Val - A) / (B - A), 0.f, 1.f);
		return C + (D - C) * T;
	}

	int GetClassId(CEntity* Entity)
	{
		auto Class = Entity ? Entity->GetClientClass() : nullptr;
		return Class ? Class->ClassID : -1;
	}

	// alive, not dormant, on the other team
	template <class Fn>
	void ForEachEnemy(CEntity* pLocal, Fn&& Callback)
	{
		auto I = GetInterfaces();
		const int LocalTeam = pLocal->GetTeam();

		for (int Index = 1; Index <= I->GlobalVars->MaxClients; ++Index)
		{
			auto Entity = I->EntityList->GetClientEntity(Index);
			if (!Entity || Entity == pLocal || Entity->IsDormant() || !Entity->IsAlive()) continue;

			const int Team = Entity->GetTeam();
			if (Team < 2 || Team == LocalTeam) continue;

			Callback(Entity);
		}
	}

	// closest point of a standing player's box (origin is the bottom centre)
	float DistanceToPlayerBox(CEntity* Player, const Vector& Pos)
	{
		const Vector& O = Player->GetAbsOrigin();
		const Vector Closest{
			std::clamp(Pos.X, O.X - HalfHumanWidth, O.X + HalfHumanWidth),
			std::clamp(Pos.Y, O.Y - HalfHumanWidth, O.Y + HalfHumanWidth),
			std::clamp(Pos.Z, O.Z, O.Z + 72.f) };
		return Length(Pos - Closest);
	}

	bool LineClear(const Vector& From, const Vector& To, unsigned int Mask, ITraceFilter& Filter)
	{
		Ray TraceRay;
		TraceRay.Init(From, To);
		CGameTrace Trace;
		GetInterfaces()->Trace->TraceRay(TraceRay, Mask, &Filter, &Trace);
		return Trace.Fraction == 1.f;
	}

	// ---------------------------------------------------------------- HE

	// CBaseGrenade::Detonate + Explode: trace down to the floor, sit 0.6u off the surface
	Vector ExplosionPos(const Vector& NadePos)
	{
		const Vector Spot = NadePos + Vector(0.f, 0.f, 8.f);

		Ray TraceRay;
		TraceRay.Init(Spot, Spot + Vector(0.f, 0.f, -32.f));
		CTraceFilter Filter{ nullptr };
		CGameTrace Trace;
		GetInterfaces()->Trace->TraceRay(TraceRay, MASK_SOLID_BRUSHONLY, &Filter, &Trace);

		if (Trace.Fraction != 1.f)
			return Trace.EndPos + Trace.Plane.Normal * 0.6f;

		return NadePos;
	}

	// GetExplosionDamageAdjustment. Only the clear line counts here: when something other than the
	// world is in the way the server scales by that object's physics density, which the client
	// can't see, so that case is treated as blocked.
	float PointExposed(const Vector& Src, const Vector& Point, CEntity* Victim)
	{
		CTraceFilter Filter{ Victim };
		return LineClear(Src, Point, MASK_SHOT, Filter) ? 1.f : 0.f;
	}

	// CCSGameRules::GetAmountOfEntityVisible
	float AmountVisible(const Vector& Src, CEntity* Player)
	{
		const Vector Feet = Player->GetAbsOrigin();
		const Vector Chest = Feet + Player->GetViewOffset();   // BodyTarget(.., false) = EyePosition()
		const Vector Head = Feet + Vector(0.f, 0.f, HumanHeight);
		const float ChestHeight = Chest.Z - Feet.Z;

		Vector Right;
		Vector::AngleVectors(Vector(0.f, Player->GetEyeAngles().Y, 0.f), nullptr, &Right);
		Right = Right * HalfHumanWidth;

		const Vector LeftSide{ Feet.X - Right.X, Feet.Y - Right.Y, Feet.Z + ChestHeight };
		const Vector RightSide{ Feet.X + Right.X, Feet.Y + Right.Y, Feet.Z + ChestHeight };

		return 0.4f * PointExposed(Src, Chest, Player)
			+ 0.2f * PointExposed(Src, Head, Player)
			+ 0.2f * PointExposed(Src, Feet, Player)
			+ 0.1f * PointExposed(Src, LeftSide, Player)
			+ 0.1f * PointExposed(Src, RightSide, Player);
	}

	// ---------------------------------------------------------------- flash

	// CTraceFilterNoPlayersAndFlashbangPassableAnims: players, weapons and grenades don't block
	class FlashTraceFilter : public ITraceFilter
	{
	public:
		bool ShouldHitEntity(CEntity* Entity, int ContentsMask) override
		{
			if (!Entity) return false;

			const int Index = Entity->GetIndex();
			if (Index >= 1 && Index <= GetInterfaces()->GlobalVars->MaxClients) return false;

			const int Group = Entity->GetCollisionGroup();
			if (Group == GroupWeapon || Group == GroupProjectile) return false;

			if (auto Class = Entity->GetClientClass(); Class && Class->NetworkName)
			{
				const std::string_view Name = Class->NetworkName;
				if (Name.find("Weapon") != Name.npos || Name.find("Grenade") != Name.npos) return false;
			}

			return true;
		}

		TraceType_t GetTraceType() const override { return TRACE_EVERYTHING; }
	};

	// (MASK_OPAQUE_AND_NPCS | CONTENTS_DEBRIS) & ~CONTENTS_OPAQUE
	constexpr unsigned int FlashMask = CONTENTS_SOLID | CONTENTS_MOVEABLE | CONTENTS_MONSTER | CONTENTS_DEBRIS;

	// PercentageOfFlashForPlayer
	float FlashPercentage(const Vector& Eye, const Vector& FlashPos)
	{
		constexpr float Fraction = 0.167f;
		constexpr float SideOffset = 75.f;

		FlashTraceFilter Filter;

		if (LineClear(Eye, FlashPos, FlashMask, Filter)) return 1.f;

		Vector Right, Up;
		Vector::AngleVectors((Eye - FlashPos).ToAngle(), nullptr, &Right, &Up);

		// move the check point out from the flash (stopping at walls), then see it from the eye
		auto Check = [&](const Vector& Offset)
		{
			Ray TraceRay;
			TraceRay.Init(FlashPos, FlashPos + Offset);
			CGameTrace Trace;
			GetInterfaces()->Trace->TraceRay(TraceRay, FlashMask, &Filter, &Trace);
			return LineClear(Eye, Trace.EndPos, FlashMask, Filter) ? Fraction : 0.f;
		};

		return Check(Up * 50.f)
			+ Check(Right * SideOffset + Up * 10.f)
			+ Check(Right * -SideOffset + Up * 10.f);
	}

	// ---------------------------------------------------------------- smoke vs fire

	// BCheckFirePointInSmokeCloud
	bool FireInSmokeCloud(const Vector& Fire, const Vector& Smoke)
	{
		const float UpToSmoke = InfernoFireRadius + 4.f;
		const float AboveSmoke = Fire.Z - Smoke.Z;

		if (AboveSmoke < -UpToSmoke) return false;
		if (AboveSmoke > SmokeAffectingZ) return false;

		float RadiusSqr = SmokeXYEquator * SmokeXYEquator;

		if (AboveSmoke > SmokeAffectingZ * 0.6f)
		{
			float Pct = RemapValClamped(AboveSmoke, SmokeAffectingZ * 0.6f, SmokeAffectingZ, 0.f, 1.f);
			Pct *= Pct;
			RadiusSqr = RemapValClamped(Pct, 0.f, 1.f, RadiusSqr, SmokeXYTop * SmokeXYTop);
		}
		else if (AboveSmoke < SmokeAffectingZ * 0.15f)
		{
			float Pct = RemapValClamped(AboveSmoke, SmokeAffectingZ * 0.1f, -UpToSmoke, 0.f, 1.f);
			Pct *= Pct;
			RadiusSqr = RemapValClamped(Pct, 0.f, 1.f, RadiusSqr, SmokeXYBottom * SmokeXYBottom);
		}

		const float DX = Fire.X - Smoke.X, DY = Fire.Y - Smoke.Y;
		return DX * DX + DY * DY <= RadiusSqr;
	}
}

float NadeOutcome::MaxHEDamage(CEntity* pLocal, const Vector& NadePos, bool& Kills)
{
	Kills = false;
	float Best = 0.f;

	// RadiusDamage: vecSrc.z += 1
	const Vector Src = ExplosionPos(NadePos) + Vector(0.f, 0.f, 1.f);
	constexpr float Sigma = HERadius / 3.f;

	ForEachEnemy(pLocal, [&](CEntity* Enemy)
	{
		// CEntitySphereQuery: the player's box has to touch the radius
		if (DistanceToPlayerBox(Enemy, Src) > HERadius) return;

		const float Visible = AmountVisible(Src, Enemy);
		if (Visible <= 0.f) return;

		const Vector Eye = Enemy->GetAbsOrigin() + Enemy->GetViewOffset();
		const float Dist = Length(Eye - Src);
		const float Damage = HEDamage * std::exp(-Dist * Dist / (2.f * Sigma * Sigma)) * Visible;

		// armour (blasts hit HITGROUP_GENERIC, which armour always covers)
		float ToHealth = Damage;
		if (const int Armor = Enemy->GetArmor(); Armor > 0)
		{
			ToHealth = Damage * ArmorRatioBase * HEArmorRatio;
			const float ToArmor = (Damage - ToHealth) * ArmorBonus;
			if (ToArmor > Armor)
				ToHealth = Damage - Armor / ArmorBonus;
		}

		if (ToHealth > Best) Best = ToHealth;
		if (ToHealth >= Enemy->GetHealth()) Kills = true;
	});

	return Best;
}

float NadeOutcome::MaxFlashDuration(CEntity* pLocal, const Vector& NadePos)
{
	float Best = 0.f;

	// RadiusFlash: vecSrc.z += 1
	const Vector Src = NadePos + Vector(0.f, 0.f, 1.f);
	constexpr float Falloff = FlashStrength / FlashRadius;

	ForEachEnemy(pLocal, [&](CEntity* Enemy)
	{
		if (DistanceToPlayerBox(Enemy, Src) > FlashRadius) return;

		const Vector Eye = Enemy->GetAbsOrigin() + Enemy->GetViewOffset();

		const float Percentage = FlashPercentage(Eye, Src);
		if (Percentage <= 0.f) return;

		const float Adjusted = FlashStrength - Length(Src - Eye) * Falloff;
		if (Adjusted <= 0.f) return;

		Vector Forward;
		Vector::AngleVectors(Enemy->GetEyeAngles(), &Forward);

		Vector LOS = Src - Eye;
		const float LOSLength = Length(LOS);
		if (LOSLength > 0.f) LOS = LOS * (1.f / LOSLength);

		const float Facing = Dot(LOS, Forward);

		float FadeTime;
		if (Facing >= 0.6f)       FadeTime = Adjusted * 2.5f;
		else if (Facing >= 0.3f)  FadeTime = Adjusted * 1.75f;
		else if (Facing >= -0.2f) FadeTime = Adjusted * 1.f;
		else                      FadeTime = Adjusted * 0.5f;

		// CCSPlayer::Blind: m_flFlashDuration = fadeTime
		const float Duration = FadeTime * Percentage;
		if (Duration > Best) Best = Duration;
	});

	return Best;
}

float NadeOutcome::ClosestEnemy(CEntity* pLocal, const Vector& NadePos)
{
	float Best = 1e9f;

	ForEachEnemy(pLocal, [&](CEntity* Enemy)
	{
		Best = std::min(Best, DistanceToPlayerBox(Enemy, NadePos));
	});

	return Best;
}

bool NadeOutcome::ExtinguishesFire(const Vector& SmokePos)
{
	auto I = GetInterfaces();
	const int Highest = I->EntityList->GetHighestEntityIndex();

	for (int Index = I->GlobalVars->MaxClients + 1; Index <= Highest; ++Index)
	{
		auto Entity = I->EntityList->GetClientEntity(Index);
		if (!Entity || Entity->IsDormant() || GetClassId(Entity) != CClientClass::CInferno) continue;

		// the inferno's origin is m_startPos; only infernos this close react to the smoke event
		const Vector Start = Entity->GetAbsOrigin();
		if (Length(SmokePos - Start) >= SmokeRadius * 4.f) continue;

		const int Count = std::clamp(Entity->GetFireCount(), 0, MaxFires);
		const int* DX = &Entity->FireXDelta();
		const int* DY = &Entity->FireYDelta();
		const int* DZ = &Entity->FireZDelta();
		const bool* Burning = &Entity->FireIsBurning();

		// smoke over the centre puts the whole fire out
		const bool AllOut = FireInSmokeCloud(Start, SmokePos);

		for (int Fire = 0; Fire < Count; ++Fire)
		{
			if (!Burning[Fire]) continue;

			if (AllOut) return true;

			const Vector Pos = Start + Vector(static_cast<float>(DX[Fire]), static_cast<float>(DY[Fire]), static_cast<float>(DZ[Fire]));
			if (FireInSmokeCloud(Pos, SmokePos)) return true;
		}
	}

	return false;
}
