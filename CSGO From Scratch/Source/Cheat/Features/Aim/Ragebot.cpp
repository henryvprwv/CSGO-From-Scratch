#include "Ragebot.h"
#include "HitChanceSampling.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <utility>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/WeaponInfo.h>
#include <Features/Aim/Autowall.h>
#include <Features/Aim/RecordSelection.h>
#include <Features/Aim/ShotLog.h>
#include <Features/Movement/Movement.h>
#include <Features/Movement/FakeDuck.h>
#include <Utility/Math/Geometry.h>
#include <Utility/Math/Math.h>

namespace
{
	// player model hitbox set 0
	enum Hitbox
	{
		HITBOX_HEAD, HITBOX_NECK, HITBOX_PELVIS, HITBOX_STOMACH, HITBOX_LOWER_CHEST, HITBOX_CHEST, HITBOX_UPPER_CHEST,
		HITBOX_RIGHT_THIGH, HITBOX_LEFT_THIGH, HITBOX_RIGHT_CALF, HITBOX_LEFT_CALF, HITBOX_RIGHT_FOOT, HITBOX_LEFT_FOOT,
		HITBOX_RIGHT_HAND, HITBOX_LEFT_HAND, HITBOX_RIGHT_UPPER_ARM, HITBOX_RIGHT_FOREARM, HITBOX_LEFT_UPPER_ARM, HITBOX_LEFT_FOREARM,
	};

	constexpr short WeaponRevolver = 64;   // needs cocking first: not handled

	std::optional<float> StoppedAirInaccuracy(CEntity& Weapon, float VerticalSpeed)
	{
		struct JumpAccuracy { short Item; float Penalty; };
		// CS:GO Legacy items_game.txt, "inaccuracy jump initial" in radians.
		constexpr JumpAccuracy JumpAccuracies[] = {
			{  1, 0.54882f }, // Desert Eagle
			{  2, 0.09586f }, // Dual Berettas
			{  3, 0.09988f }, // Five-SeveN
			{  4, 0.09662f }, // Glock-18
			{  7, 0.10094f }, // AK-47
			{  8, 0.10156f }, // AUG
			{  9, 0.17286f }, // AWP
			{ 10, 0.09477f }, // FAMAS
			{ 11, 0.10769f }, // G3SG1
			{ 13, 0.10539f }, // Galil AR
			{ 14, 0.11827f }, // M249
			{ 16, 0.09441f }, // M4A4
			{ 17, 0.03499f }, // MAC-10
			{ 19, 0.10460f }, // P90
			{ 23, 0.05541f }, // MP5-SD
			{ 24, 0.04721f }, // UMP-45
			{ 25, 0.10038f }, // XM1014
			{ 26, 0.04590f }, // PP-Bizon
			{ 27, 0.05264f }, // MAG-7
			{ 28, 0.11629f }, // Negev
			{ 29, 0.05012f }, // Sawed-Off
			{ 30, 0.07117f }, // Tec-9
			{ 31, 0.09662f }, // Zeus x27
			{ 32, 0.09660f }, // P2000
			{ 33, 0.05541f }, // MP7
			{ 34, 0.03728f }, // MP9
			{ 35, 0.10970f }, // Nova
			{ 36, 0.09662f }, // P250
			{ 38, 0.10769f }, // SCAR-20
			{ 39, 0.07879f }, // SG 553
			{ 40, 0.20872f }, // SSG 08
			{ 60, 0.09677f }, // M4A1-S
			{ 61, 0.09660f }, // USP-S
			{ 63, 0.09662f }, // CZ75-Auto
		};

		const auto Stats = std::ranges::find(JumpAccuracies, Weapon.GetItemDefinitionIndex(), &JumpAccuracy::Item);
		if (Stats == std::end(JumpAccuracies)) return std::nullopt;

		constexpr auto PenaltyKey = FNV::HashConst("CWeaponCSBase->m_fAccuracyPenalty");
		if (!GetNetVars()->Data.contains(PenaltyKey)) return std::nullopt;

		const auto Interfaces = GetInterfaces();
		const auto JumpImpulse = Interfaces->ReadCvarFloat("sv_jump_impulse");
		const auto AirScale = Interfaces->ReadCvarFloat("weapon_air_spread_scale");
		if (!JumpImpulse || !std::isfinite(*JumpImpulse) || *JumpImpulse <= 0.f
			|| !AirScale || !std::isfinite(*AirScale) || *AirScale < 0.f) return std::nullopt;

		// The current accuracy penalty includes the airborne stance and recent shots.
		// Stopping horizontally still leaves the penalty from projected vertical speed.
		const float BasePenalty = Weapon.GetAccuracyPenalty();
		if (!std::isfinite(VerticalSpeed) || !std::isfinite(BasePenalty) || BasePenalty < 0.f)
			return std::nullopt;
		const float NormalizedSpeed = std::sqrt(std::abs(VerticalSpeed) / *JumpImpulse);
		const float JumpTerm = std::clamp((NormalizedSpeed - 0.25f) / 0.75f, 0.f, 2.f);
		return std::min(BasePenalty + JumpTerm * Stats->Penalty * *AirScale, 1.f);
	}

	bool IsGun(int Type)
	{
		switch (Type)
		{
		case WEAPONTYPE_PISTOL:
		case WEAPONTYPE_SUBMACHINEGUN:
		case WEAPONTYPE_RIFLE:
		case WEAPONTYPE_SHOTGUN:
		case WEAPONTYPE_SNIPER_RIFLE:
		case WEAPONTYPE_MACHINEGUN:
		case WEAPONTYPE_TASER:
			return true;
		default:
			return false;
		}
	}

	bool IsEnemy(CEntity* Local, CEntity* Entity)
	{
		if (!Entity || Entity == Local || Entity->IsDormant() || !Entity->IsAlive() || Entity->Immune()) return false;
		const int Team = Entity->GetTeam();
		return Team >= 2 && Team != Local->GetTeam();
	}

	// the hitboxes the menu has switched on, most valuable first
	int EnabledHitboxes(std::array<int, 19>& Out)
	{
		const auto& S = GetConfig()->Aim.Rage;
		int Count = 0;
		auto Add = [&](std::initializer_list<int> List) { for (int H : List) Out[Count++] = H; };

		if (S.Head)    Add({ HITBOX_HEAD });
		if (S.Chest)   Add({ HITBOX_UPPER_CHEST, HITBOX_CHEST, HITBOX_LOWER_CHEST });
		if (S.Stomach) Add({ HITBOX_STOMACH, HITBOX_PELVIS });
		if (S.Legs)    Add({ HITBOX_RIGHT_THIGH, HITBOX_LEFT_THIGH, HITBOX_RIGHT_CALF, HITBOX_LEFT_CALF });
		if (S.Arms)    Add({ HITBOX_RIGHT_UPPER_ARM, HITBOX_LEFT_UPPER_ARM, HITBOX_RIGHT_FOREARM, HITBOX_LEFT_FOREARM });
		if (S.Feet)    Add({ HITBOX_RIGHT_FOOT, HITBOX_LEFT_FOOT });
		return Count;
	}

	// the world only (no players): for "where would the player be" traces
	struct WorldOnlyFilter : ITraceFilter
	{
		bool ShouldHitEntity(CEntity* Entity, int) override
		{
			if (!Entity) return false;
			const int Index = Entity->GetIndex();
			return Index < 1 || Index > GetInterfaces()->GlobalVars->MaxClients;
		}
		TraceType_t GetTraceType() const override { return TRACE_EVERYTHING; }
	};

	// keeps the movement the player asked for after the command's yaw changed
	void FixMovement(CUserCmd* Cmd, float OldYaw)
	{
		const float Old = OldYaw * Geometry::Deg2Rad;
		const float New = Cmd->ViewAngles.Y * Geometry::Deg2Rad;

		const float WorldX = Cmd->ForwardMove * std::cos(Old) + Cmd->SideMove * std::sin(Old);
		const float WorldY = Cmd->ForwardMove * std::sin(Old) - Cmd->SideMove * std::cos(Old);

		Cmd->ForwardMove = Clamp(WorldX * std::cos(New) + WorldY * std::sin(New), -450.f, 450.f);
		Cmd->SideMove = Clamp(WorldX * std::sin(New) - WorldY * std::cos(New), -450.f, 450.f);
	}

	matrix3x4_t HitboxTransform(const mstudiobbox_t& Box, const matrix3x4_t& Bone)
	{
		if (Box.AngOffsetOrientation.LengthSqr() == 0.f) return Bone;

		Vector Forward, Right, Up;
		Vector::AngleVectors(Box.AngOffsetOrientation, &Forward, &Right, &Up);
		const Vector X = Geometry::TransformDirection(Forward, Bone);
		const Vector Y = Geometry::TransformDirection(Right * -1.f, Bone);
		const Vector Z = Geometry::TransformDirection(Up, Bone);
		const Vector Origin = Bone.GetOrigin();
		return { X.X, Y.X, Z.X, Origin.X, X.Y, Y.Y, Z.Y, Origin.Y, X.Z, Y.Z, Z.Z, Origin.Z };
	}

	void MultiPoint(const mstudiobbox_t& Box, const matrix3x4_t& HitboxToWorld, const Vector& Centre,
		const Vector& Eye, float Scale, std::vector<Vector>& Out)
	{
		if (!(Scale > 0.f)) return;
		Scale = std::min(Scale, 0.95f);

		const Vector Span = Box.BBMax - Box.BBMin;
		if (Box.CapsuleRadius <= 0.f)
		{
			// The box path samples halfway to either local X face at full scale.
			if (Span.X <= 0.f) return;
			const Vector Offset = Geometry::TransformDirection({ Span.X * 0.5f * std::min(Scale, 0.5f), 0.f, 0.f }, HitboxToWorld);
			Out.push_back(Centre + Offset);
			Out.push_back(Centre - Offset);
			return;
		}

		const Vector WorldSpan = Geometry::TransformDirection(Span, HitboxToWorld);
		const float Length = Geometry::Length(WorldSpan);
		const Vector Axis = Length > 0.f ? WorldSpan * (1.f / Length) : Vector{};
		Vector View = Geometry::Normalized(Centre - Eye);
		if (View.IsZero()) View = { 1.f, 0.f, 0.f };

		Vector Side = Geometry::Cross(Axis, View);
		if (Side.LengthSqr() < 1e-8f)
		{
			// A sphere or an end-on capsule has no projected long axis.
			const Vector Reference = std::abs(View.Z) < 0.99f ? Vector{ 0.f, 0.f, 1.f } : Vector{ 0.f, 1.f, 0.f };
			Side = Geometry::Cross(Reference, View);
		}
		Side = Geometry::Normalized(Side);
		const Vector Up = Geometry::Normalized(Geometry::Cross(View, Side));
		const auto Offset = [&](const Vector& Dir)
		{
			const float Surface = Geometry::CapsuleSurfaceDistance(Dir, Axis, Length * 0.5f, Box.CapsuleRadius);
			return Dir * (Surface * Scale);
		};

		const Vector SideOffset = Offset(Side);
		const Vector UpOffset = Offset(Up);
		Out.push_back(Centre + SideOffset);
		Out.push_back(Centre - SideOffset);
		Out.push_back(Centre + UpOffset);
		Out.push_back(Centre - UpOffset);
		Out.push_back(Centre + Offset(Geometry::Normalized(Up + Side)));
		Out.push_back(Centre + Offset(Geometry::Normalized(Up - Side)));
	}
}

Ragebot* GetRagebot()
{
	static Ragebot GRagebot{};
	return &GRagebot;
}

// Exact repeats are common in adjacent records. Scope the cache to one target and eye position.
struct Ragebot::ScanDamageCache
{
	struct Entry
	{
		Vector Point{};
		int Group = -1;
		Autowall::Result Damage;
	};
	std::array<Entry, 512> Entries{};

	Entry& Slot(const Vector& Point, int Group)
	{
		const auto X = std::bit_cast<std::uint32_t>(Point.X);
		const auto Y = std::bit_cast<std::uint32_t>(Point.Y);
		const auto Z = std::bit_cast<std::uint32_t>(Point.Z);
		const auto Key = X ^ std::rotl(Y, 11) ^ std::rotl(Z, 21) ^ (static_cast<std::uint32_t>(Group) * 0x9E3779B9u);
		return Entries[(Key ^ (Key >> 9) ^ (Key >> 18) ^ (Key >> 27)) & (Entries.size() - 1)];
	}
};

// Report whether the point passes damage checks, independently of whether it improves Best.
bool Ragebot::ScanPoint(const Context& Ctx, CEntity* Target, const Vector& Point, int HitGroup, bool IsCentre,
	float Health, AimPoint& Best, ScanDamageCache& Cache) const
{
	const auto& S = GetConfig()->Aim.Rage;

	const float WallDamage = S.LethalOverride ? std::min(static_cast<float>(S.MinDamageWall), Health) : static_cast<float>(S.MinDamageWall);
	auto& Entry = Cache.Slot(Point, HitGroup);
	if (Entry.Group != HitGroup || Entry.Point.X != Point.X || Entry.Point.Y != Point.Y || Entry.Point.Z != Point.Z)
		Entry = { Point, HitGroup, Autowall::Simulate(Ctx.Local, Ctx.Info, Ctx.WeaponType, Ctx.Eye, Point, Target,
			HitGroup, S.AutoWall, WallDamage) };
	const auto Result = Entry.Damage;
	if (Result.Damage < 1.f) return false;

	const bool Lethal = Result.Damage >= Health;
	const float MinDamage = static_cast<float>(Result.Penetrations > 0 ? S.MinDamageWall : S.MinDamage);

	if (!(Result.Damage >= MinDamage || (S.LethalOverride && Lethal))) return false;

	// more damage is better, but past lethal it doesn't matter: then centre points and
	// (if asked) the body win, since they are easier to hit
	float Score = std::min(Result.Damage, Health);
	if (IsCentre) Score += 0.5f;
	if (S.PreferBody && Lethal && HitGroup != HITGROUP_HEAD) Score += 1000.f;

	if (Score > Best.Score)
		Best = { Point, HitGroup, Result.Damage, Score };
	return true;
}

bool Ragebot::ScanRecord(const Context& Ctx, CEntity* Target, const Backtrack::Record& Record, AimPoint& Out,
	ScanDamageCache& Cache, bool Collect, bool FirstValid) const
{
	const auto& S = GetConfig()->Aim.Rage;

	auto Hdr = Record.Model ? GetInterfaces()->ModelInfo->GetStudioModel(Record.Model) : nullptr;
	auto Set = Hdr ? Hdr->HitboxSet(0) : nullptr;
	if (!Set) return false;

	std::array<int, 19> Hitboxes{};
	const int Count = EnabledHitboxes(Hitboxes);
	const float Health = static_cast<float>(Target->GetHealth());

	bool Found = false;
	for (int N = 0; N < Count; ++N)
	{
		const int Index = Hitboxes[N];
		if (Index >= Set->NumHitboxes) continue;

		const mstudiobbox_t* Box = Set->Hitbox(Index);
		if (Box->Bone < 0 || Box->Bone >= 128) continue;

		const float MaxPointScore = Health + (S.PreferBody && Box->Group != HITGROUP_HEAD ? 1000.f : 0.f);
		if (Out.Score >= MaxPointScore + 0.5f) continue;

		const matrix3x4_t HitboxToWorld = HitboxTransform(*Box, Record.Bones[Box->Bone]);
		const Vector Centre = Geometry::Transform((Box->BBMin + Box->BBMax) * 0.5f, HitboxToWorld);

		// centre first: it is the easiest to hit. Multipoints only when the centre is blocked
		// or too weak (that's usually a body part peeking out from cover).
		if (ScanPoint(Ctx, Target, Centre, Box->Group, true, Health, Out, Cache))
		{
			Found = true;
			if (FirstValid) break;
			continue;
		}
		if (Out.Score >= MaxPointScore) continue;

		const bool IsHead = Index == HITBOX_HEAD;
		Points.clear();
		MultiPoint(*Box, HitboxToWorld, Centre, Ctx.Eye, IsHead ? S.HeadScale : S.BodyScale, Points);

		for (const Vector& Point : Points)
		{
			Found |= ScanPoint(Ctx, Target, Point, Box->Group, false, Health, Out, Cache);
			if ((FirstValid && Found) || Out.Score >= MaxPointScore) break;
		}
		if (FirstValid && Found) break;
	}

	// for drawing: the centre and multipoints of every enabled hitbox (MultiPoint is only maths;
	// the multipoints above are only built when the centre is no good)
	if (Collect && S.ShowPoints)
	{
		for (int N = 0; N < Count; ++N)
		{
			const int Index = Hitboxes[N];
			if (Index >= Set->NumHitboxes) continue;
			const mstudiobbox_t* Box = Set->Hitbox(Index);
			if (Box->Bone < 0 || Box->Bone >= 128) continue;

			const matrix3x4_t HitboxToWorld = HitboxTransform(*Box, Record.Bones[Box->Bone]);
			const Vector Centre = Geometry::Transform((Box->BBMin + Box->BBMax) * 0.5f, HitboxToWorld);
			DrawPoints.push_back({ Centre, true });

			const bool IsHead = Index == HITBOX_HEAD;
			Points.clear();
			MultiPoint(*Box, HitboxToWorld, Centre, Ctx.Eye, IsHead ? S.HeadScale : S.BodyScale, Points);
			for (const Vector& Point : Points) DrawPoints.push_back({ Point, false });
		}
	}

	return Found;
}

// Of all the ways the spread can throw this bullet, do enough of them hurt the target?
// Same maths as FX_FireBullets (fx_cs_shared.cpp): x = r0 * cos(t0) * inaccuracy + r1 * cos(t1) * spread
// (same for y with sin), dir = forward + x * right + y * up. The server picks its own seed
// (sv_usercmd_custom_random_seed 1), so the odds are all that can be known in advance.
//
// For every sampled ray, use the nearest intersected hitbox along the way. With
// "needs damage" on, the bullet is then run to that point (Autowall: walls, penetration, hit group,
// armor) and only counts if it still does the min damage (or kills). Otherwise a ray grazing an arm,
// or one that hits a wall in front of the head, would count as a hit.
bool Ragebot::HitChance(const Context& Ctx, CEntity* Target, const Vector& AimAngles, const Vector& AimPosition,
	const Backtrack::Record& Record, float Inaccuracy, float Spread) const
{
	const auto& S = GetConfig()->Aim.Rage;
	if (S.HitChance <= 0) return true;

	// garbage from a wrong vtable index: don't shoot on it
	if (!std::isfinite(Inaccuracy) || !std::isfinite(Spread) || Inaccuracy < 0.f || Spread < 0.f || Inaccuracy + Spread > 1.f)
		return false;

	const float Range = Ctx.Info->Range;
	if (!std::isfinite(Range) || Range <= 0.f) return false;
	auto Hdr = Record.Model ? GetInterfaces()->ModelInfo->GetStudioModel(Record.Model) : nullptr;
	auto Set = Hdr ? Hdr->HitboxSet(0) : nullptr;
	if (!Set) return false;

	struct HitboxShape
	{
		Vector A, B; // world-space capsule start or local box bounds
		Vector Axis;
		Vector CentreFromEye;
		float BoundRadiusSquared;
		float Length;
		float Radius;
		int Group;
		matrix3x4_t BoxToWorld;
	};
	std::array<HitboxShape, 32> Shapes{};
	int ShapeCount = 0;

	for (int H = 0; H < Set->NumHitboxes && ShapeCount < static_cast<int>(Shapes.size()); ++H)
	{
		const mstudiobbox_t* Box = Set->Hitbox(H);
		if (Box->Bone < 0 || Box->Bone >= 128) continue;

		HitboxShape& Shape = Shapes[ShapeCount++];
		Shape.Radius = Box->CapsuleRadius;
		Shape.Group = Box->Group;
		const matrix3x4_t HitboxToWorld = HitboxTransform(*Box, Record.Bones[Box->Bone]);
		if (Shape.Radius > 0.f)
		{
			Shape.A = Geometry::Transform(Box->BBMin, HitboxToWorld);
			const Vector Span = Geometry::TransformDirection(Box->BBMax - Box->BBMin, HitboxToWorld);
			Shape.Length = Geometry::Length(Span);
			Shape.Axis = Shape.Length > 0.f ? Span * (1.f / Shape.Length) : Vector{};
			Shape.CentreFromEye = Shape.A - Ctx.Eye + Span * 0.5f;
			const float BoundRadius = Shape.Length * 0.5f + Shape.Radius + 0.25f;
			Shape.BoundRadiusSquared = BoundRadius * BoundRadius;
		}
		else
		{
			Shape.A = Box->BBMin;
			Shape.B = Box->BBMax;
			Shape.BoxToWorld = HitboxToWorld;
		}
	}
	if (!ShapeCount) return false;

	Vector Forward, Right, Up;
	Vector::AngleVectors(AimAngles, &Forward, &Right, &Up);

	const auto& Samples = HitChanceSampling::Samples();
	const int Total = Inaccuracy + Spread == 0.f ? 1 : std::clamp(S.HitChanceSamples, 16, HitChanceSampling::SeedCount);
	const int Needed = HitChanceSampling::RequiredHits(Total, S.HitChance);
	const float Health = static_cast<float>(Target->GetHealth());
	const Vector ToAim = AimPosition - Ctx.Eye;
	float NegevExponent = 0.f;
	if (Ctx.Weapon->GetItemDefinitionIndex() == 28
		&& GetNetVars()->Data.contains(FNV::HashConst("CWeaponCSBase->m_flRecoilIndex")))
	{
		const float Recoil = Ctx.Weapon->GetRecoilIndex();
		if (std::isfinite(Recoil) && Recoil >= 0.f && Recoil < 3.f) NegevExponent = (3.f - Recoil) * (3.f - Recoil);
	}

	struct SampleHit { Vector Direction; float Distance; int Group; };
	std::array<SampleHit, HitChanceSampling::SeedCount> SampleHits;
	int Hits = 0;
	for (int I = 0; I < Total; ++I)
	{
		const auto& Sample = Samples[I];
		float Radius0 = Sample.InaccuracyRadius;
		float Radius1 = Sample.SpreadRadius;
		if (NegevExponent > 0.f)
		{
			Radius0 = 1.f - std::pow(Radius0, NegevExponent);
			Radius1 = 1.f - std::pow(Radius1, NegevExponent);
		}
		Radius0 *= Inaccuracy;
		Radius1 *= Spread;

		const float X = Radius0 * Sample.InaccuracyX + Radius1 * Sample.SpreadX;
		const float Y = Radius0 * Sample.InaccuracyY + Radius1 * Sample.SpreadY;

		const Vector Dir = Geometry::Normalized(Forward + Right * X + Up * Y);
		const float AimDistance = std::clamp(Geometry::Dot(ToAim, Dir), 0.f, Range);
		if ((ToAim - Dir * AimDistance).LengthSqr() > 50.f * 50.f)
		{
			if (Hits + Total - I - 1 < Needed) return false;
			continue;
		}

		float Nearest = -1.f;
		int NearestIndex = -1;
		for (int H = 0; H < ShapeCount; ++H)
		{
			const HitboxShape& Shape = Shapes[H];
			const float TraceRange = Nearest >= 0.f ? Nearest : Range;
			const bool IsCapsule = Shape.Radius > 0.f;
			if (IsCapsule)
			{
				const float Projection = std::clamp(Geometry::Dot(Shape.CentreFromEye, Dir), 0.f, TraceRange);
				if ((Shape.CentreFromEye - Dir * Projection).LengthSqr() > Shape.BoundRadiusSquared) continue;
			}
			float Exit = 0.f;
			const float T = IsCapsule
				? Geometry::RayCapsuleEntry(Ctx.Eye, Dir, TraceRange, Shape.A, Shape.Axis, Shape.Length, Shape.Radius)
				: Geometry::RayBox(Ctx.Eye, Dir, TraceRange, Shape.A, Shape.B, Shape.BoxToWorld, Exit);
			if (T >= 0.f && (Nearest < 0.f || T < Nearest))
			{
				Nearest = T;
				NearestIndex = H;
			}
		}

		if (NearestIndex >= 0)
		{
			if (S.HitChanceDamage) SampleHits[Hits] = { Dir, Nearest, Shapes[NearestIndex].Group };
			++Hits;
		}
		if (!S.HitChanceDamage && Hits >= Needed) return true;
		if (Hits + (Total - I - 1) < Needed) return false;   // can't make it any more
	}

	if (!S.HitChanceDamage || Hits < Needed) return Hits >= Needed;

	// A record that cannot pass the geometric test needs no engine traces.
	const float WallDamage = S.LethalOverride ? std::min(static_cast<float>(S.MinDamageWall), Health) : static_cast<float>(S.MinDamageWall);
	int DamagingHits = 0;
	for (int I = 0; I < Hits; ++I)
	{
		const auto& Hit = SampleHits[I];
		const Vector Point = Ctx.Eye + Hit.Direction * std::min(Range, Hit.Distance + 0.01f);
		const auto Result = Autowall::Simulate(Ctx.Local, Ctx.Info, Ctx.WeaponType, Ctx.Eye, Point, Target,
			Hit.Group, S.AutoWall, WallDamage);
		const float MinDamage = static_cast<float>(Result.Penetrations > 0 ? S.MinDamageWall : S.MinDamage);
		if (Result.Damage >= 1.f && (Result.Damage >= MinDamage || (S.LethalOverride && Result.Damage >= Health)))
			++DamagingHits;
		if (DamagingHits >= Needed) return true;
		if (DamagingHits + (Hits - I - 1) < Needed) return false;
	}
	return false;
}

// Small squares on the scanned points: centres bright, multipoints dimmer, the aimed one bigger and red.
// They come from the last command that scanned; gone after a moment without a scan.
void Ragebot::OnPaintTraverse()
{
	const auto& S = GetConfig()->Aim.Rage;
	if (!(S.ShowPoints || S.ShowAim) || !Keybinds::IsOn(S)) return;
	if (GetTickCount64() / 1000.0 - DrawTime > 0.25) return;

	auto I = GetInterfaces();
	const float* C = S.PointColor;
	const int R = static_cast<int>(C[0] * 255.f), G = static_cast<int>(C[1] * 255.f), B = static_cast<int>(C[2] * 255.f);
	const int A = static_cast<int>(C[3] * 255.f);

	auto Square = [&](const Vector& World, int Half)
	{
		Vector Screen;
		if (I->DebugOverlay->ScreenPosition(World, Screen)) return;   // behind the camera
		const int X = static_cast<int>(Screen.X), Y = static_cast<int>(Screen.Y);
		I->Surface->DrawFilledRect(X - Half, Y - Half, X + Half + 1, Y + Half + 1);
	};

	for (const DrawPoint& P : DrawPoints)
	{
		if (!S.ShowPoints) break;
		I->Surface->DrawSetColor(0, 0, 0, A / 2);
		Square(P.Position, P.Centre ? 3 : 2);
		I->Surface->DrawSetColor(R, G, B, P.Centre ? A : A * 2 / 3);
		Square(P.Position, P.Centre ? 2 : 1);
	}

	if (HasDrawAim && S.ShowAim)
	{
		const int AR = 255, AG = DrawAimAhead ? 160 : 60, AB = DrawAimAhead ? 40 : 60;

		// a line from the crosshair, then a marker on the point
		Vector Screen;
		if (!I->DebugOverlay->ScreenPosition(DrawAim, Screen))
		{
			int W = 0, H = 0;
			I->Engine->GetScreenSize(W, H);
			I->Surface->DrawSetColor(AR, AG, AB, 140);
			I->Surface->DrawLine(W / 2, H / 2, static_cast<int>(Screen.X), static_cast<int>(Screen.Y));
		}
		I->Surface->DrawSetColor(0, 0, 0, 255);
		Square(DrawAim, 4);
		I->Surface->DrawSetColor(AR, AG, AB, 255);
		Square(DrawAim, 3);
	}
}

void Ragebot::OnCreateMove(CUserCmd* Cmd, const Vector& InitialVelocity, bool StartedOnGround)
{
	const auto& S = GetConfig()->Aim.Rage;
	if (!Keybinds::IsOn(S)) return;

	// without auto fire, only help shots the player takes
	if (!S.AutoFire && !(Cmd->Buttons & IN_ATTACK)) return;

	auto I = GetInterfaces();
	auto Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	auto Weapon = Local->GetActiveWeapon();
	if (!Weapon || Weapon->GetClip() <= 0) return;

	const int WeaponType = Weapon->GetWeaponType();
	if (!IsGun(WeaponType) || Weapon->GetItemDefinitionIndex() == WeaponRevolver) return;

	const CCSWeaponInfo* Info = Weapon->GetWeaponData();
	if (!Info) return;

	const float Interval = I->GlobalVars->IntervalPerTick;
	const auto Prediction = GetEnginePrediction();
	const float Curtime = Prediction->IsActive() ? Prediction->GetCurtime() : Local->GetTickBase() * Interval;
	const float ReadyAt = std::max(Weapon->GetNextPrimaryAttack(), Local->GetNextAttack());
	const bool CanShoot = Curtime >= ReadyAt;
	const bool NeedsScope = S.AutoScope && WeaponType == WEAPONTYPE_SNIPER_RIFLE && !Local->IsScoped();
	constexpr int StopLeadTicks = 3;
	const bool SlowWalkMode = S.AutoStopMode == Config::RageStopSlowWalk;
	const bool AccuracyStopMode = S.AutoStopMode == Config::RageStopAccuracy;
	const bool OnGround = (Local->GetFlags() & FL_ONGROUND) != 0;
	const bool GroundStopState = (SlowWalkMode || AccuracyStopMode) ? StartedOnGround : OnGround;
	const bool StopOnGround = S.AutoStop && GroundStopState && Curtime + StopLeadTicks * Interval >= ReadyAt;
	std::optional<Movement::AirBrake> AirBrake;
	if (!NeedsScope && S.AutoStop && S.AirAutoStop && !StartedOnGround && !OnGround && Prediction->IsActive() && S.HitChance > 0)
	{
		AirBrake = GetMovement()->PlanAirStop(*Local, *Weapon, InitialVelocity);
		if (AirBrake && ReadyAt > Curtime + AirBrake->StopTime + Interval) AirBrake.reset();
	}

	// Outside the stopping window a cycling weapon has no action to take.
	if (!CanShoot && !NeedsScope && !StopOnGround && !AirBrake) return;
	const bool SetupOnly = NeedsScope || (!CanShoot && !AirBrake);

	// fake duck: the client's eye is pulled down to our crouched model's head; shoot from where the
	// server will (the batch's standing command)
	Vector Eye = Local->GetEyePosition();
	GetFakeDuck()->GetShootPosition(Eye);
	const Context Ctx{ Local, Weapon, Info, WeaponType, Eye };

	DrawPoints.clear();
	HasDrawAim = false;
	DrawAimAhead = false;
	DrawTime = GetTickCount64() / 1000.0;
	auto Lagcomp = GetBacktrack();
	const bool UseBacktrack = Keybinds::IsOn(GetConfig()->Aim.Backtrack);
	std::optional<Backtrack::RecordTiming> Timing;

	// ---- candidates: every enemy with valid records, in any direction ----
	struct Candidate
	{
		CEntity* Entity;
		float CrosshairAlignment;
		std::vector<const Backtrack::Record*> Records;
	};
	std::array<Candidate, 64> Candidates{};
	int CandidateCount = 0;
	Vector AimDirection{};
	if (S.Target == 0) Vector::AngleVectors(Cmd->ViewAngles, &AimDirection);

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		auto Entity = I->EntityList->GetClientEntity(Index);
		if (!IsEnemy(Local, Entity)) continue;

		const auto& List = Lagcomp->GetRecords(Index);
		if (List.empty()) continue;
		if (!Timing) Timing = Lagcomp->GetRecordTiming(UseBacktrack);

		Candidate C{ Entity, -1.f, {} };
		C.Records = RecordSelection::Collect(List, UseBacktrack, [&](const Backtrack::Record& Record)
		{
			return Timing->IsValid(Record.SimulationTime);
		});

		if (C.Records.empty()) continue;
		// Angle only orders the "closest to crosshair" mode; it never excludes records.
		if (S.Target == 0)
			for (const auto* Record : C.Records)
			{
				const Vector To = Geometry::Normalized(Record->Head - Ctx.Eye);
				const float Alignment = To.LengthSqr() > 0.f ? Geometry::Dot(AimDirection, To) : -1.f;
				C.CrosshairAlignment = std::max(C.CrosshairAlignment, std::min(Alignment, 1.f));
			}
		Candidates[CandidateCount++] = std::move(C);
	}

	if (!CandidateCount) return;

	// closest / weakest first: the first one with a shot is taken. "Most damage" scans everyone.
	if (S.Target == 0)
		std::stable_sort(Candidates.begin(), Candidates.begin() + CandidateCount, [](const Candidate& A, const Candidate& B) { return A.CrosshairAlignment > B.CrosshairAlignment; });
	else if (S.Target == 2)
		std::stable_sort(Candidates.begin(), Candidates.begin() + CandidateCount, [](const Candidate& A, const Candidate& B) { return A.Entity->GetHealth() < B.Entity->GetHealth(); });

	struct ShotOption
	{
		CEntity* Target;
		const Backtrack::Record* Record;
		AimPoint Point;
	};
	std::vector<std::vector<ShotOption>> Shots(CandidateCount);
	std::array<bool, 64> Scanned{};

	auto Scan = [&](std::size_t N, const Context& From, bool Collect)
	{
		if (Scanned[N]) return;
		Scanned[N] = true;
		const Candidate& C = Candidates[N];
		auto& Options = Shots[N];
		Options.clear();
		Options.reserve(C.Records.size());
		ScanDamageCache Cache;

		for (std::size_t R = 0; R < C.Records.size(); ++R)
		{
			// Scan independently: a higher-damage record may fail hit chance later.
			AimPoint Point;
			if (!ScanRecord(From, C.Entity, *C.Records[R], Point, Cache, Collect && R == 0, SetupOnly)) continue;
			Options.push_back({ C.Entity, C.Records[R], Point });
			if (SetupOnly) break;
		}

		if (!SetupOnly) RecordSelection::Rank(Options);
	};

	auto Select = [&](const Context& From, bool Collect, const auto& Accept)
	{
		return RecordSelection::Select(Shots, S.Target == 1 && !SetupOnly, Accept,
			[&](std::size_t N) { Scan(N, From, Collect); });
	};

	const auto AnyShot = [](const ShotOption&) { return true; };
	const ShotOption* BestShot = Select(Ctx, true, AnyShot);

	// ---- nothing to shoot from here: is there something a short move away? ----
	// The same scan again, from where the eye will be ScopeAhead seconds on. Found: scope now,
	// scoping takes time (quick scope).
	if (!BestShot)
	{
		Vector Velocity = Local->GetVelocity();
		Velocity.Z = 0.f;
		const bool Moving = Velocity.LengthSqr() > 10.f * 10.f;

		const bool ScopeProbe = NeedsScope && S.ScopeAhead > 0.f && Moving;
		if (!ScopeProbe) return;

		WorldOnlyFilter Filter;

		// scan from the eye moved by Offset (stopped short of walls)
		auto Probe = [&](const Vector& Offset)
		{
			Ray R;
			R.Init(Ctx.Eye, Ctx.Eye + Offset);
			CGameTrace Trace;
			I->Trace->TraceRay(R, MASK_PLAYERSOLID, &Filter, &Trace);
			const Vector From = Ctx.Eye + Offset * std::max(0.f, Trace.Fraction - 0.05f);
			if ((From - Ctx.Eye).LengthSqr() == 0.f) return false;

			const Context FromCtx{ Local, Weapon, Info, WeaponType, From };
			Scanned.fill(false);   // cached points belong to the previous eye position
			BestShot = Select(FromCtx, false, AnyShot);
			return BestShot != nullptr;
		};

		if (!Probe(Velocity * S.ScopeAhead)) return;

		DrawAim = BestShot->Point.Position;
		HasDrawAim = true;
		DrawAimAhead = true;

		// quick scope
		Cmd->Buttons |= IN_ATTACK2;
		return;
	}

	DrawAim = BestShot->Point.Position;
	HasDrawAim = true;

	auto BrakeOnGround = [&]
	{
		if (SlowWalkMode) GetMovement()->SlowWalk(Cmd, InitialVelocity, *Weapon);
		else if (AccuracyStopMode) GetMovement()->AccuracyStop(Cmd, InitialVelocity, *Weapon);
		else GetMovement()->QuickStop(Cmd, true);
	};

	// snipers are useless unscoped
	if (NeedsScope)
	{
		Cmd->Buttons |= IN_ATTACK2;
		if (StopOnGround) BrakeOnGround();
		return;
	}

	if (!CanShoot && !AirBrake)
	{
		if (StopOnGround) BrakeOnGround();
		return;
	}

	float Inaccuracy = 0.f;
	float Spread = 0.f;
	const auto ShotAngles = [&](const ShotOption& Shot)
	{
		return Geometry::SanitizeAngles((Shot.Point.Position - Ctx.Eye).ToAngle());
	};
	if (S.HitChance > 0)
	{
		// Refresh the penalty after movement prediction, then use it for both estimates.
		Weapon->UpdateAccuracyPenalty();
		Inaccuracy = Weapon->GetInaccuracy();
		Spread = Weapon->GetSpread();
	}
	if (AirBrake)
	{
		const auto Gravity = I->ReadCvarFloat("sv_gravity");
		if (Gravity && std::isfinite(*Gravity) && *Gravity >= 0.f)
		{
			const float VerticalSpeed = InitialVelocity.Z - *Gravity * AirBrake->StopTime;
			const auto Stopped = StoppedAirInaccuracy(*Weapon, VerticalSpeed);
			if (Stopped)
			{
				const auto BrakeShot = Select(Ctx, true, [&](const ShotOption& Shot)
				{
					return HitChance(Ctx, Shot.Target, ShotAngles(Shot), Shot.Point.Position, *Shot.Record, *Stopped, Spread);
				});
				if (BrakeShot) GetMovement()->AirStop(Cmd, InitialVelocity, *AirBrake);
			}
		}
	}
	if (!CanShoot) return;

	// Test ranked alternatives without repeating the damage scan. Hit chance uses the
	// current accuracy for firing; the stopped estimate above only plans movement.
	BestShot = Select(Ctx, true, [&](const ShotOption& Shot)
	{
		return S.HitChance <= 0 || HitChance(Ctx, Shot.Target, ShotAngles(Shot), Shot.Point.Position, *Shot.Record, Inaccuracy, Spread);
	});
	if (!BestShot)
	{
		if (StopOnGround) BrakeOnGround();
		return;
	}

	if (StopOnGround && (SlowWalkMode || AccuracyStopMode)) BrakeOnGround();
	DrawAim = BestShot->Point.Position;

	// the server adds aim punch * weapon_recoil_scale (2) to the command's angles
	const float OldYaw = Cmd->ViewAngles.Y;
	Cmd->ViewAngles = Geometry::SanitizeAngles(ShotAngles(*BestShot) - Local->GetAimPunch() * 2.f);
	FixMovement(Cmd, OldYaw);

	if (!S.Silent)
		I->Engine->SetViewAngles(Cmd->ViewAngles);

	if (S.AutoFire)
		Cmd->Buttons |= IN_ATTACK;

	// rewind the target to the record we aimed at
	Cmd->TickCount = Timing->TickCountFor(*BestShot->Record);
	Lagcomp->MarkTickChosen();

	// for the miss log: what we aimed at (kept only if IN_ATTACK survives to the end of the command)
	const int TargetIndex = BestShot->Target->GetIndex();
	const auto& TargetRecords = Lagcomp->GetRecords(TargetIndex);
	const int BacktrackTicks = TargetRecords.empty() ? 0 : static_cast<int>(std::lround(
		(TargetRecords.front().SimulationTime - BestShot->Record->SimulationTime) / Interval));
	GetShotLog()->Prepare(TargetIndex, Ctx.Eye, BestShot->Point.Position, BestShot->Point.HitGroup, BestShot->Point.Damage,
		S.HitChance, BacktrackTicks, *BestShot->Record);
}
