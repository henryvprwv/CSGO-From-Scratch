#include "Ragebot.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <random>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/WeaponInfo.h>
#include <Features/Aim/Autowall.h>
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

	// Fixed random numbers for the hit chance test. fx_cs_shared.cpp draws, per bullet:
	// inaccuracy density, inaccuracy angle, spread density, spread angle (all uniform).
	// The server seeds its own RNG, so any good uniform set gives the same odds.
	const std::array<std::array<float, 4>, 256>& SpreadSamples()
	{
		static const auto Table = []
		{
			std::array<std::array<float, 4>, 256> T{};
			std::mt19937 Rng(0x5EED);
			std::uniform_real_distribution<float> U(0.f, 1.f);
			for (auto& Row : T)
				for (auto& V : Row) V = U(Rng);
			return T;
		}();
		return Table;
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

	// Points on one hitbox capsule: the centre, and (Scale > 0) points pushed out towards the
	// capsule's edge, sideways as seen from the eye (plus the top of the head). All stay inside it.
	void MultiPoint(const mstudiobbox_t* Box, const matrix3x4_t& Bone, const Vector& Eye, float Scale, bool IsHead, std::vector<Vector>& Out)
	{
		const Vector A = Geometry::Transform(Box->BBMin, Bone);
		const Vector B = Geometry::Transform(Box->BBMax, Bone);
		const Vector Centre = (A + B) * 0.5f;

		if (Scale <= 0.f || Box->CapsuleRadius <= 0.f) return;

		const float Radius = Box->CapsuleRadius * std::clamp(Scale, 0.f, 0.95f);

		Vector Axis = Geometry::Normalized(B - A);
		if (Axis.IsZero()) Axis = { 0.f, 0.f, 1.f };

		Vector Side = Geometry::Normalized(Geometry::Cross(Geometry::Normalized(Centre - Eye), Axis));
		if (Side.IsZero()) Side = Geometry::Normalized(Geometry::Cross(Geometry::Normalized(Centre - Eye), Vector{ 0.f, 0.f, 1.f }));
		if (Side.IsZero()) return;

		Out.push_back(Centre + Side * Radius);
		Out.push_back(Centre - Side * Radius);

		if (IsHead)
			Out.push_back(Centre + Vector{ 0.f, 0.f, Radius });
	}
}

Ragebot* GetRagebot()
{
	static Ragebot GRagebot{};
	return &GRagebot;
}

// Is Point worth shooting, and better than what Best holds?
bool Ragebot::ScanPoint(const Context& Ctx, CEntity* Target, const Vector& Point, int HitGroup, bool IsCentre, AimPoint& Best) const
{
	const auto& S = GetConfig()->Aim.Rage;

	const auto Result = Autowall::Simulate(Ctx.Local, Ctx.Info, Ctx.WeaponType, Ctx.Eye, Point, Target, HitGroup);
	if (Result.Damage < 1.f) return false;
	if (Result.Penetrations > 0 && !S.AutoWall) return false;

	const float Health = static_cast<float>(Target->GetHealth());
	const bool Lethal = Result.Damage >= Health;
	const float MinDamage = static_cast<float>(Result.Penetrations > 0 ? S.MinDamageWall : S.MinDamage);

	if (!(Result.Damage >= MinDamage || (S.LethalOverride && Lethal))) return false;

	// more damage is better, but past lethal it doesn't matter: then centre points and
	// (if asked) the body win, since they are easier to hit
	float Score = std::min(Result.Damage, Health);
	if (IsCentre) Score += 0.5f;
	if (S.PreferBody && Lethal && HitGroup != HITGROUP_HEAD) Score += 1000.f;

	if (Score <= Best.Score) return false;

	Best.Position = Point;
	Best.HitGroup = HitGroup;
	Best.Damage = Result.Damage;
	Best.Score = Score;
	return true;
}

bool Ragebot::ScanRecord(const Context& Ctx, CEntity* Target, const Backtrack::Record& Record, AimPoint& Out, bool Collect) const
{
	const auto& S = GetConfig()->Aim.Rage;

	auto Hdr = Record.Model ? GetInterfaces()->ModelInfo->GetStudioModel(Record.Model) : nullptr;
	auto Set = Hdr ? Hdr->HitboxSet(0) : nullptr;
	if (!Set) return false;

	std::array<int, 19> Hitboxes{};
	const int Count = EnabledHitboxes(Hitboxes);

	bool Found = false;
	for (int N = 0; N < Count; ++N)
	{
		const int Index = Hitboxes[N];
		if (Index >= Set->NumHitboxes) continue;

		const mstudiobbox_t* Box = Set->Hitbox(Index);
		if (Box->Bone < 0 || Box->Bone >= 128) continue;

		const matrix3x4_t& Bone = Record.Bones[Box->Bone];
		const Vector Centre = (Geometry::Transform(Box->BBMin, Bone) + Geometry::Transform(Box->BBMax, Bone)) * 0.5f;

		// centre first: it is the easiest to hit. Multipoints only when the centre is blocked
		// or too weak (that's usually a body part peeking out from cover).
		if (ScanPoint(Ctx, Target, Centre, Box->Group, true, Out))
		{
			Found = true;
			continue;
		}

		const bool IsHead = Index == HITBOX_HEAD;
		Points.clear();
		MultiPoint(Box, Bone, Ctx.Eye, IsHead ? S.HeadScale : S.BodyScale, IsHead, Points);

		for (const Vector& Point : Points)
			Found |= ScanPoint(Ctx, Target, Point, Box->Group, false, Out);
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

			const matrix3x4_t& Bone = Record.Bones[Box->Bone];
			DrawPoints.push_back({ (Geometry::Transform(Box->BBMin, Bone) + Geometry::Transform(Box->BBMax, Bone)) * 0.5f, true });

			const bool IsHead = Index == HITBOX_HEAD;
			Points.clear();
			MultiPoint(Box, Bone, Ctx.Eye, IsHead ? S.HeadScale : S.BodyScale, IsHead, Points);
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
// For every sampled ray: the first hitbox capsule it enters along the way is the one it hits. With
// "needs damage" on, the bullet is then run to that point (Autowall: walls, penetration, hit group,
// armor) and only counts if it still does the min damage (or kills). Otherwise a ray grazing an arm,
// or one that hits a wall in front of the head, would count as a hit.
bool Ragebot::HitChance(const Context& Ctx, CEntity* Target, const Vector& AimAngles, const Backtrack::Record& Record) const
{
	const auto& S = GetConfig()->Aim.Rage;
	if (S.HitChance <= 0) return true;

	// m_fAccuracyPenalty is only brought up to date when the weapon thinks (ItemPostFrame). Prediction
	// has already moved the player for this command, so update it now: otherwise the inaccuracy is the
	// one from the last frame (still running, still in the air, ...).
	Ctx.Weapon->UpdateAccuracyPenalty();
	const float Inaccuracy = Ctx.Weapon->GetInaccuracy();
	const float Spread = Ctx.Weapon->GetSpread();

	// garbage from a wrong vtable index: don't shoot on it
	if (!std::isfinite(Inaccuracy) || !std::isfinite(Spread) || Inaccuracy < 0.f || Spread < 0.f || Inaccuracy + Spread > 1.f)
		return false;

	// perfectly accurate (scoped AWP standing still, etc.)
	if (Inaccuracy + Spread < 1e-5f) return true;

	auto Hdr = Record.Model ? GetInterfaces()->ModelInfo->GetStudioModel(Record.Model) : nullptr;
	auto Set = Hdr ? Hdr->HitboxSet(0) : nullptr;
	if (!Set) return false;

	struct Capsule { Vector A, B; float Radius; int Group; };
	std::array<Capsule, 32> Capsules{};
	int CapsuleCount = 0;

	for (int H = 0; H < Set->NumHitboxes && CapsuleCount < static_cast<int>(Capsules.size()); ++H)
	{
		const mstudiobbox_t* Box = Set->Hitbox(H);
		if (Box->CapsuleRadius <= 0.f || Box->Bone < 0 || Box->Bone >= 128) continue;

		const matrix3x4_t& Bone = Record.Bones[Box->Bone];
		Capsules[CapsuleCount++] = { Geometry::Transform(Box->BBMin, Bone), Geometry::Transform(Box->BBMax, Bone), Box->CapsuleRadius, Box->Group };
	}
	if (!CapsuleCount) return false;

	Vector Forward, Right, Up;
	Vector::AngleVectors(AimAngles, &Forward, &Right, &Up);

	const auto& Samples = SpreadSamples();
	const int Total = std::clamp(S.HitChanceSamples, 16, static_cast<int>(Samples.size()));
	const int Needed = static_cast<int>(std::ceil(Total * std::clamp(S.HitChance, 0, 100) / 100.f));
	const float Range = Ctx.Info->Range;
	const float Health = static_cast<float>(Target->GetHealth());

	int Hits = 0;
	for (int I = 0; I < Total; ++I)
	{
		const auto& R = Samples[I];
		const float Radius0 = R[0] * Inaccuracy, Theta0 = R[1] * 2.f * Geometry::Pi;
		const float Radius1 = R[2] * Spread, Theta1 = R[3] * 2.f * Geometry::Pi;

		const float X = Radius0 * std::cos(Theta0) + Radius1 * std::cos(Theta1);
		const float Y = Radius0 * std::sin(Theta0) + Radius1 * std::sin(Theta1);

		const Vector Dir = Geometry::Normalized(Forward + Right * X + Up * Y);

		// the first capsule along the ray
		float Nearest = -1.f;
		int NearestIndex = -1;
		for (int C = 0; C < CapsuleCount; ++C)
		{
			const float T = Geometry::RayCapsule(Ctx.Eye, Dir, Range, Capsules[C].A, Capsules[C].B, Capsules[C].Radius);
			if (T >= 0.f && (Nearest < 0.f || T < Nearest))
			{
				Nearest = T;
				NearestIndex = C;
			}
		}

		bool Hit = NearestIndex >= 0;
		if (Hit && S.HitChanceDamage)
		{
			// a little way into the capsule, so the end point is inside the body part, not on its skin
			const Capsule& C = Capsules[NearestIndex];
			const Vector Point = Ctx.Eye + Dir * (Nearest + C.Radius * 0.5f);
			const auto Result = Autowall::Simulate(Ctx.Local, Ctx.Info, Ctx.WeaponType, Ctx.Eye, Point, Target, C.Group);

			const float MinDamage = static_cast<float>(Result.Penetrations > 0 ? S.MinDamageWall : S.MinDamage);
			Hit = Result.Damage >= 1.f
				&& (Result.Penetrations == 0 || S.AutoWall)
				&& (Result.Damage >= std::min(MinDamage, Health) || (S.LethalOverride && Result.Damage >= Health));
		}

		if (Hit) ++Hits;

		if (Hits >= Needed) return true;
		if (Hits + (Total - I - 1) < Needed) return false;   // can't make it any more
	}

	return Hits >= Needed;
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

void Ragebot::OnCreateMove(CUserCmd* Cmd)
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

	// ---- candidates: enemies inside the FOV, with the records worth scanning ----
	struct Candidate
	{
		CEntity* Entity;
		float Fov;
		const Backtrack::Record* Records[2];
		int RecordCount;
	};
	std::array<Candidate, 64> Candidates{};
	int CandidateCount = 0;

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		auto Entity = I->EntityList->GetClientEntity(Index);
		if (!IsEnemy(Local, Entity)) continue;

		const auto& List = Lagcomp->GetRecords(Index);
		if (List.empty()) continue;

		Candidate C{ Entity, Geometry::AngleTo(Ctx.Eye, Cmd->ViewAngles, List.front().Head), {}, 0 };
		if (C.Fov > S.Fov) continue;

		// the newest update, and the oldest one the server still rewinds to
		if (Lagcomp->IsValid(List.front().SimulationTime))
			C.Records[C.RecordCount++] = &List.front();

		if (UseBacktrack)
		{
			for (auto It = List.rbegin(); It != List.rend(); ++It)
			{
				if (&*It == &List.front()) break;
				if (Lagcomp->IsValid(It->SimulationTime))
				{
					C.Records[C.RecordCount++] = &*It;
					break;
				}
			}
		}

		if (C.RecordCount) Candidates[CandidateCount++] = C;
	}

	if (!CandidateCount) return;

	// closest / weakest first: the first one with a shot is taken. "Most damage" scans everyone.
	if (S.Target == 0)
		std::sort(Candidates.begin(), Candidates.begin() + CandidateCount, [](const Candidate& A, const Candidate& B) { return A.Fov < B.Fov; });
	else if (S.Target == 2)
		std::sort(Candidates.begin(), Candidates.begin() + CandidateCount, [](const Candidate& A, const Candidate& B) { return A.Entity->GetHealth() < B.Entity->GetHealth(); });

	CEntity* BestTarget = nullptr;
	const Backtrack::Record* BestRecord = nullptr;
	AimPoint BestPoint;

	auto Select = [&](const Context& From, bool Collect)
	{
		for (int N = 0; N < CandidateCount; ++N)
		{
			const Candidate& C = Candidates[N];

			AimPoint TargetBest;
			const Backtrack::Record* TargetRecord = nullptr;

			for (int R = 0; R < C.RecordCount; ++R)
			{
				const float Before = TargetBest.Score;
				if (ScanRecord(From, C.Entity, *C.Records[R], TargetBest, Collect && R == 0) && TargetBest.Score > Before)
					TargetRecord = C.Records[R];
			}

			if (!TargetRecord) continue;

			if (!BestTarget || TargetBest.Damage > BestPoint.Damage)
			{
				BestTarget = C.Entity;
				BestRecord = TargetRecord;
				BestPoint = TargetBest;
			}

			if (S.Target != 1) break;
		}
	};

	Select(Ctx, true);

	const bool NeedsScope = S.AutoScope && WeaponType == WEAPONTYPE_SNIPER_RIFLE && !Local->IsScoped();

	// ---- nothing to shoot from here: is there something a short move away? ----
	// The same scan again, from where the eye will be ScopeAhead seconds on. Found: scope now,
	// scoping takes time (quick scope).
	if (!BestTarget)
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

			const Context FromCtx{ Local, Weapon, Info, WeaponType, From };
			Select(FromCtx, false);
			return BestTarget != nullptr;
		};

		if (!Probe(Velocity * S.ScopeAhead)) return;

		DrawAim = BestPoint.Position;
		HasDrawAim = true;
		DrawAimAhead = true;

		// quick scope
		Cmd->Buttons |= IN_ATTACK2;
		return;
	}

	DrawAim = BestPoint.Position;
	HasDrawAim = true;

	const Vector AimAngles = Geometry::SanitizeAngles((BestPoint.Position - Ctx.Eye).ToAngle());
	const bool OnGround = (Local->GetFlags() & FL_ONGROUND) != 0;

	// can the gun fire on this command? (gpGlobals->curtime on the server = tick base * interval)
	const float Interval = I->GlobalVars->IntervalPerTick;
	const float Curtime = GetEnginePrediction()->IsActive() ? GetEnginePrediction()->GetCurtime()
		: Local->GetTickBase() * Interval;
	const float ReadyAt = std::max(Weapon->GetNextPrimaryAttack(), Local->GetNextAttack());
	const bool CanShoot = Curtime >= ReadyAt;

	// Auto stop only around the shot: while the gun is cycling (bolt, deploy, between bursts) you
	// keep moving. It starts a few ticks early, since slowing down to an accurate speed takes a moment.
	constexpr int StopLeadTicks = 3;
	const bool StopNow = S.AutoStop && OnGround && Curtime + StopLeadTicks * Interval >= ReadyAt;

	// full stop, or slow walk: keep moving just under the speed that costs accuracy
	auto Stop = [&]
	{
		if (S.AutoStopMode == 1) GetMovement()->SlowWalk(Cmd);
		else GetMovement()->QuickStop(Cmd, true);
	};

	// snipers are useless unscoped
	if (NeedsScope)
	{
		Cmd->Buttons |= IN_ATTACK2;
		if (StopNow) Stop();
		return;
	}

	if (!CanShoot)
	{
		if (StopNow) Stop();
		return;
	}

	// Under 34% of the weapon's speed, moving adds no inaccuracy (GetInaccuracy remaps speed from there),
	// so slow walk never needs to go slower: a failed hit chance there is distance / the gun, not speed.
	if (!HitChance(Ctx, BestTarget, AimAngles, *BestRecord))
	{
		if (StopNow) Stop();
		return;
	}

	// the server adds aim punch * weapon_recoil_scale (2) to the command's angles
	const float OldYaw = Cmd->ViewAngles.Y;
	Cmd->ViewAngles = Geometry::SanitizeAngles(AimAngles - Local->GetAimPunch() * 2.f);
	FixMovement(Cmd, OldYaw);

	if (!S.Silent)
		I->Engine->SetViewAngles(Cmd->ViewAngles);

	if (S.AutoFire)
		Cmd->Buttons |= IN_ATTACK;

	// rewind the target to the record we aimed at
	Cmd->TickCount = Lagcomp->TickCountFor(*BestRecord);
	Lagcomp->MarkTickChosen();

	// for the miss log: what we aimed at (kept only if IN_ATTACK survives to the end of the command)
	const int TargetIndex = BestTarget->GetIndex();
	const auto& TargetRecords = Lagcomp->GetRecords(TargetIndex);
	const int BacktrackTicks = TargetRecords.empty() ? 0 : static_cast<int>(std::lround(
		(TargetRecords.front().SimulationTime - BestRecord->SimulationTime) / Interval));
	GetShotLog()->Prepare(TargetIndex, Ctx.Eye, BestPoint.Position, BestPoint.HitGroup, BestPoint.Damage,
		S.HitChance, BacktrackTicks, *BestRecord);
}
