#include "NadePred.h"

#include <cmath>
#include <cstring>
#include <utility>

#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CClientClass.h>
#include <Core/Interfaces/Interfaces.h>
#include <Utility/Math/Math.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>

#include "NadeOutcome.h"

namespace
{
	// basecsgrenade_projectile.h
	constexpr float GrenadeGravity = 0.4f;
	constexpr float GrenadeElasticity = 0.45f;

	// weapon script "throw velocity" (750 for every CS:GO grenade)
	constexpr float ThrowVelocity = 750.f;

	// ResolveFlyCollisionCustom
	constexpr float SleepSpeedSqr = 20.f * 20.f;
	constexpr float HardHitSpeedSqr = 96000.f;
	constexpr int   MaxBounces = 20;

	// DangerSoundThink / Think_Detonate re-check interval
	constexpr float ThinkInterval = 0.2f;

	// stop simulating after this long no matter what
	constexpr float MaxSimTime = 20.f;

	constexpr unsigned int ContentsGrenadeClip = 0x80000;
	constexpr unsigned short SurfSky = 0x4;

	// CBaseCSGrenadeProjectile::PhysicsSolidMaskForEntity
	constexpr unsigned int NadeMask =
		(ContentsGrenadeClip | MASK_SOLID | MASK_VISIBLE_AND_NPCS | CONTENTS_HITBOX) & ~CONTENTS_DEBRIS;
	constexpr unsigned int NadeMaskDebris =
		(ContentsGrenadeClip | MASK_SOLID) & ~CONTENTS_MONSTER;

	// CBaseEntity::PhysicsPushEntity: line trace retry when the sweep starts inside something
	constexpr unsigned int StuckRetryMask =
		ContentsGrenadeClip | CONTENTS_SOLID | CONTENTS_MOVEABLE | CONTENTS_WINDOW | CONTENTS_GRATE;

	const Vector NadeMins{ -2.f, -2.f, -2.f };
	const Vector NadeMaxs{ 2.f, 2.f, 2.f };

	// public/const.h (CS:GO, no PORTAL2 groups)
	enum CollisionGroup : int
	{
		GROUP_NONE = 0,
		GROUP_DEBRIS,
		GROUP_DEBRIS_TRIGGER,
		GROUP_INTERACTIVE_DEBRIS,
		GROUP_INTERACTIVE,
		GROUP_PLAYER,
		GROUP_BREAKABLE_GLASS,
		GROUP_VEHICLE,
		GROUP_PLAYER_MOVEMENT,
		GROUP_NPC,
		GROUP_IN_VEHICLE,
		GROUP_WEAPON,
		GROUP_VEHICLE_CLIP,
		GROUP_PROJECTILE,
		GROUP_DOOR_BLOCKER,
		GROUP_PASSABLE_DOOR,
		GROUP_DISSOLVING,
		GROUP_PUSHAWAY,
		GROUP_NPC_ACTOR,
		GROUP_NPC_SCRIPTED,
		GROUP_PZ_CLIP,
		GROUP_DEBRIS_BLOCK_PROJECTILE,
	};

	// CCSGameRules::ShouldCollide + CGameRules::ShouldCollide
	bool ShouldCollide(int G0, int G1)
	{
		if (G0 > G1) std::swap(G0, G1);

		// CCSGameRules
		if (G0 == GROUP_PLAYER_MOVEMENT && G1 == GROUP_WEAPON) return false;
		if ((G0 == GROUP_PLAYER || G0 == GROUP_PLAYER_MOVEMENT) && G1 == GROUP_PUSHAWAY) return false;
		if (G0 == GROUP_DEBRIS && G1 == GROUP_PUSHAWAY) return true;

		// CGameRules
		if (G0 == GROUP_PROJECTILE && G1 == GROUP_DEBRIS_BLOCK_PROJECTILE) return true;
		if (G0 == GROUP_DEBRIS_BLOCK_PROJECTILE || G1 == GROUP_DEBRIS_BLOCK_PROJECTILE) return false;
		if (G0 == GROUP_IN_VEHICLE || G1 == GROUP_IN_VEHICLE) return false;
		if (G1 == GROUP_DOOR_BLOCKER && G0 != GROUP_NPC) return false;
		if (G0 == GROUP_PLAYER && G1 == GROUP_PASSABLE_DOOR) return false;
		if (G0 == GROUP_DEBRIS || G0 == GROUP_DEBRIS_TRIGGER) return false;
		if ((G0 == GROUP_DISSOLVING || G1 == GROUP_DISSOLVING) && G0 != GROUP_NONE) return false;
		if (G0 == GROUP_INTERACTIVE_DEBRIS && G1 == GROUP_INTERACTIVE_DEBRIS) return false;
		if (G0 == GROUP_INTERACTIVE_DEBRIS && (G1 == GROUP_PLAYER_MOVEMENT || G1 == GROUP_PLAYER)) return false;
		if (G0 == GROUP_BREAKABLE_GLASS && G1 == GROUP_BREAKABLE_GLASS) return false;
		if (G1 == GROUP_INTERACTIVE && G0 != GROUP_NONE) return false;

		// projectiles hit everything but debris, weapons and other projectiles
		if (G1 == GROUP_PROJECTILE && (G0 == GROUP_DEBRIS || G0 == GROUP_WEAPON || G0 == GROUP_PROJECTILE)) return false;

		if (G1 == GROUP_WEAPON && (G0 == GROUP_VEHICLE || G0 == GROUP_PLAYER || G0 == GROUP_NPC || G0 == GROUP_WEAPON)) return false;
		if (G0 == GROUP_VEHICLE_CLIP || G1 == GROUP_VEHICLE_CLIP) return G0 == GROUP_VEHICLE;

		return true;
	}

	int GetClassId(CEntity* Entity)
	{
		if (!Entity) return -1;
		auto Class = Entity->GetClientClass();
		return Class ? Class->ClassID : -1;
	}

	// CTraceFilterSimple as the server builds it for the grenade (UTIL_TraceEntity)
	class NadeTraceFilter : public ITraceFilter
	{
	public:
		NadeTraceFilter(CEntity* Thrower, int Group, const std::vector<CEntity*>& Ignore)
			: Thrower(Thrower), Group(Group), Ignore(Ignore) {}

		bool ShouldHitEntity(CEntity* Entity, int ContentsMask) override
		{
			if (!Entity) return false;

			// PassServerEntityFilter: the grenade's owner is the thrower
			if (Entity == Thrower) return false;

			// things that broke / died earlier in this simulation
			for (auto Skip : Ignore)
				if (Entity == Skip) return false;

			const int Other = Entity->GetCollisionGroup();

			// CBaseEntity::ShouldCollide
			if (Other == GROUP_DEBRIS && !(ContentsMask & CONTENTS_DEBRIS)) return false;

			return ShouldCollide(Group, Other);
		}

		TraceType_t GetTraceType() const override { return TRACE_EVERYTHING; }

	private:
		CEntity* Thrower;
		int Group;
		const std::vector<CEntity*>& Ignore;
	};

	float Dot(const Vector& A, const Vector& B)
	{
		return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
	}

	Vector Normalized(const Vector& V)
	{
		const float Len = std::sqrt(V.LengthSqr());
		return Len > 0.f ? V * (1.f / Len) : Vector{ 0.f, 0.f, 0.f };
	}

	// CBaseEntity::PhysicsClipVelocity
	Vector ClipVelocity(const Vector& In, const Vector& Normal, float Overbounce)
	{
		constexpr float StopEpsilon = 0.1f;

		const float Backoff = Dot(In, Normal) * Overbounce;
		Vector Out = In - Normal * Backoff;

		if (Out.X > -StopEpsilon && Out.X < StopEpsilon) Out.X = 0.f;
		if (Out.Y > -StopEpsilon && Out.Y < StopEpsilon) Out.Y = 0.f;
		if (Out.Z > -StopEpsilon && Out.Z < StopEpsilon) Out.Z = 0.f;

		return Out;
	}

	float GetGravity()
	{
		// ICvar::FindVar = 15, ConVar::GetFloat = 12 (CS:GO)
		auto Cvar = GetInterfaces()->ConVar;
		if (auto SvGravity = GetMemory()->Call<void*>(Cvar, 15, "sv_gravity"))
			return GetMemory()->Call<float>(SvGravity, 12);

		return 800.f;
	}

	int TimeToTicks(float Time, float Interval)
	{
		return static_cast<int>(0.5f + Time / Interval);
	}

	// Everything about the grenade entity that changes while it flies
	struct NadeState
	{
		CEntity* Thrower = nullptr;
		int Group = GROUP_PROJECTILE;      // becomes INTERACTIVE_DEBRIS / DEBRIS like on the server
		std::vector<CEntity*> Ignore;       // broken glass, dead chickens
		CEntity* LastHit = nullptr;         // m_lastHitPlayer

		unsigned int Mask() const
		{
			return Group == GROUP_DEBRIS ? NadeMaskDebris : NadeMask;
		}

		void TraceHull(const Vector& Start, const Vector& End, CGameTrace& Trace) const
		{
			NadeTraceFilter Filter(Thrower, Group, Ignore);
			GetInterfaces()->Trace->TraceHull(Start, End, NadeMins, NadeMaxs, Mask(), &Filter, &Trace);
		}

		void TraceLine(const Vector& Start, const Vector& End, unsigned int TraceMask, CGameTrace& Trace) const
		{
			NadeTraceFilter Filter(Thrower, Group, Ignore);
			Ray TraceRay;
			TraceRay.Init(Start, End);
			GetInterfaces()->Trace->TraceRay(TraceRay, TraceMask, &Filter, &Trace);
		}

		// CBaseEntity::PhysicsPushEntity
		void Push(Vector& Pos, const Vector& Move, CGameTrace& Trace)
		{
			TraceHull(Pos, Pos + Move, Trace);

			// started inside something: the grenade turns into interactive debris and retries with a line
			if (Trace.StartSolid)
			{
				Group = GROUP_INTERACTIVE_DEBRIS;
				TraceLine(Pos - Move, Pos + Move, StuckRetryMask, Trace);
			}

			if (Trace.Fraction > 0.f)
				Pos = Trace.EndPos;
		}

		// CBaseEntity::UpdateWaterState: bottom centre of the box, world water only
		static bool InWater(const Vector& Pos)
		{
			const Vector Bottom{ Pos.X, Pos.Y, Pos.Z + NadeMins.Z };
			return (GetInterfaces()->Trace->GetPointContentsWorldOnly(Bottom, MASK_WATER) & MASK_WATER) != 0;
		}
	};

	// CMolotovProjectile::BounceTouch (+ Detonate bailing on sky)
	bool MolotovDetonatesOnTouch(const CGameTrace& Trace, float MinDetonateCos)
	{
		if (!Trace.Ent || Trace.Fraction >= 1.f) return false;

		const int Id = GetClassId(Trace.Ent);

		// breakables and ladders never break the bottle
		if (Id == CClientClass::CBreakableSurface || Id == CClientClass::CFuncLadder) return false;

		// combat characters: wait until we hit the environment
		if (Id == CClientClass::CCSPlayer || Id == CClientClass::CHostage) return false;

		// only on surfaces flatter than weapon_molotov_maxdetonateslope
		if (Trace.Plane.Normal.Z < MinDetonateCos) return false;

		// Detonate() returns without exploding on sky
		if (Trace.Surface.Flags & SurfSky) return false;

		return true;
	}

	constexpr float Deg2Rad = 3.14159265f / 180.f;
	constexpr float Rad2Deg = 180.f / 3.14159265f;

	struct ThrowSetup
	{
		Vector Src;
		Vector Velocity;
		float YawCorrection = 0.f;   // added to the view yaw by straight throw
	};

	// CBaseCSGrenade::ThrowGrenade for a throw that happens Lead seconds from now.
	// The player is extrapolated by its current velocity (gravity if airborne) for those seconds.
	ThrowSetup BuildThrow(CEntity* pLocal, const Vector& ViewAngles, float ThrowStrength, float Lead, bool Straight)
	{
		ThrowSetup Out;

		Vector Origin = pLocal->GetAbsOrigin();
		Vector PlayerVel = pLocal->GetVelocity();

		if (Lead > 0.f)
		{
			Origin += PlayerVel * Lead;
			if (!(pLocal->GetFlags() & FL_ONGROUND))
			{
				const float G = GetGravity();
				Origin.Z -= 0.5f * G * Lead * Lead;
				PlayerVel.Z -= G * Lead;
			}
		}

		// GetFinalAimAngle() = eye angles + aim punch
		Vector AngThrow = ViewAngles + pLocal->GetAimPunch();

		if (AngThrow.X > 90.f) AngThrow.X -= 360.f;
		else if (AngThrow.X < -90.f) AngThrow.X += 360.f;

		// +10 degrees up when looking level, 0 when looking straight up/down
		AngThrow.X -= 10.f * (90.f - std::fabs(AngThrow.X)) / 90.f;

		float Speed = Clamp(ThrowVelocity * 0.9f, 15.f, 750.f);
		Speed *= Lerp(ThrowStrength, 0.3f, 1.f);

		// Straight throw: the nade gets PlayerVel * 1.25 on top of Forward * Speed. Turn the yaw so the
		// sideways part of Forward * Speed cancels the sideways part of that push:
		//   Speed * cos(pitch) * sin(newYaw - yaw) + 1.25 * (PlayerVel . Left) = 0
		if (Straight)
		{
			const float Yaw = AngThrow.Y * Deg2Rad;
			const Vector Left{ -std::sin(Yaw), std::cos(Yaw), 0.f };
			const float Sideways = 1.25f * Dot(PlayerVel, Left);
			const float Across = Speed * std::cos(AngThrow.X * Deg2Rad);

			if (Across > 1.f)
			{
				Out.YawCorrection = -std::asin(Clamp(Sideways / Across, -1.f, 1.f)) * Rad2Deg;
				AngThrow.Y += Out.YawCorrection;
			}
		}

		Vector Forward;
		Vector::AngleVectors(AngThrow, &Forward);

		// server: GetAbsOrigin() + GetViewOffset(). Not the client eye position, which
		// CS:GO bends with the head bone / landing animation and wobbles from frame to frame.
		Vector Src = Origin + pLocal->GetViewOffset();
		Src += Vector(0.f, 0.f, Lerp(ThrowStrength, -12.f, 0.f));

		// spawn 16u ahead, pulled back if a wall is closer (UTIL_TraceHull with the player as skip, COLLISION_GROUP_NONE)
		CGameTrace Trace;
		{
			std::vector<CEntity*> NoIgnore;
			NadeTraceFilter Filter(pLocal, GROUP_NONE, NoIgnore);
			GetInterfaces()->Trace->TraceHull(Src, Src + Forward * 22.f, NadeMins, NadeMaxs,
				MASK_SOLID | ContentsGrenadeClip, &Filter, &Trace);
		}

		Out.Src = Trace.EndPos - Forward * 6.f;
		Out.Velocity = Forward * Speed + PlayerVel * 1.25f;
		return Out;
	}

	// Keeps the movement this command asks for the same after its yaw changed
	void FixMovement(CUserCmd* Cmd, float OldYaw)
	{
		const float Old = OldYaw * Deg2Rad;
		const float New = Cmd->ViewAngles.Y * Deg2Rad;

		// forward = (cos, sin), right = (sin, -cos)
		const float WorldX = Cmd->ForwardMove * std::cos(Old) + Cmd->SideMove * std::sin(Old);
		const float WorldY = Cmd->ForwardMove * std::sin(Old) - Cmd->SideMove * std::cos(Old);

		Cmd->ForwardMove = Clamp(WorldX * std::cos(New) + WorldY * std::sin(New), -450.f, 450.f);
		Cmd->SideMove = Clamp(WorldX * std::sin(New) - WorldY * std::cos(New), -450.f, 450.f);
	}
}

NadePred* GetNadePred()
{
	static NadePred GNadePred{};
	return &GNadePred;
}

void NadePred::Clear()
{
	Preview = Trajectory{};
	HasPreview = false;
}

NadePred::NadeType NadePred::GetNadeType(short ItemDefinitionIndex)
{
	switch (ItemDefinitionIndex)
	{
	case 43: return NadeType::Flash;
	case 44: return NadeType::HE;
	case 45: return NadeType::Smoke;
	case 46: // molotov
	case 48: return NadeType::Molotov; // incendiary
	case 47: return NadeType::Decoy;
	default: return NadeType::None;
	}
}

// CBaseCSGrenade::ThrowGrenade
void NadePred::OnCreateMove(CUserCmd* Cmd)
{
	Clear();

	if (!Keybinds::IsOn(GetConfig()->NadePred)) return;

	auto pLocal = CEntity::GetLocalPlayer();
	auto Weapon = pLocal ? pLocal->GetActiveWeapon() : nullptr;

	if (!Weapon || Weapon->GetWeaponType() != WEAPONTYPE_GRENADE) return;

	const NadeType Type = GetNadeType(Weapon->GetItemDefinitionIndex());
	if (Type == NadeType::None) return;

	// What CBaseCSGrenade::ItemPostFrame will do with THIS command. The weapon's netvars
	// are from the previous command; curtime is this command's (m_nTickBase * interval).
	const float Interval = GetInterfaces()->GlobalVars->IntervalPerTick;
	const int TickBase = pLocal->GetTickBase();
	const float Curtime = TickBase * Interval;

	const bool PinPulled = Weapon->IsPinPulled();
	const float ThrowTime = Weapon->GetThrowTime();
	const bool Holding = (Cmd->Buttons & (IN_ATTACK | IN_ATTACK2)) != 0;

	const auto& Settings = GetConfig()->NadePred;

	const auto& Auto = Settings.AutoRelease;
	const bool AutoOn = Keybinds::IsOn(Settings.AutoRelease);
	const bool Idle = !PinPulled && ThrowTime <= 0.f;   // nade out, nothing pulled or thrown

	// a new pull: whatever auto release did last time is over
	if (Idle) AutoReleased = AutoPulled = false;

	// nothing to show and nothing to throw by itself
	const bool AutoThrows = AutoOn && !Auto.OnlyPinPulled;
	if (Idle && Settings.OnlyPinPulled && !AutoThrows) return;

	// Straight throw: its own key, or (switched on) every nade auto release lets go of. The preview
	// auto release judges has to be the throw it will make, so it is straight too then.
	const bool StraightKey = Keybinds::IsOn(Settings.StraightThrow, Settings.StraightThrowBind);
	const bool StraightAuto = Settings.StraightThrow && Keybinds::IsOn(Settings.AutoRelease);
	const bool Straight = StraightKey || (StraightAuto && (ThrowTime <= 0.f || AutoReleased));

	// Preview = what happens if the nade is let go on this command. Letting go means no buttons,
	// so m_flThrowStrength does not move this tick (the Approach only runs while a button is held).
	// m_fThrowTime = curtime + 0.1 on release; the nade spawns on the first command whose
	// curtime > m_fThrowTime, with that command's angles and the player's position by then.
	const float SpawnAfter = ThrowTime > 0.f ? ThrowTime : Curtime + 0.1f;
	int LeadTicks = 0;
	while ((TickBase + LeadTicks) * Interval <= SpawnAfter && LeadTicks < 64)
		++LeadTicks;

	const float ThrowStrength = Clamp(Weapon->GetThrowStrength(), 0.f, 1.f);
	const ThrowSetup Setup = BuildThrow(pLocal, Cmd->ViewAngles, ThrowStrength, LeadTicks * Interval, Straight);

	Simulate(pLocal, Type, Setup.Src, Setup.Velocity, Preview);
	Preview.StartTime = GetInterfaces()->GlobalVars->RealTime;
	HasPreview = !Idle || !Settings.OnlyPinPulled;

	const bool Good = AutoOn && (PinPulled || AutoThrows) && ShouldAutoRelease(pLocal, Type, Preview);

	// Not held: with "only with pin pulled" off, pull the pin itself once the throw from here is good
	// (the preview assumes the nade spawns 0.1 s after letting go, same as a held one), then hold
	// it until it is let go below.
	if (AutoThrows && Idle && !Holding && Good)
	{
		Cmd->Buttons |= IN_ATTACK;
		AutoPulled = true;
		return;
	}
	if (AutoPulled && PinPulled && !Holding)
		Cmd->Buttons |= IN_ATTACK;

	// auto release: let go now if the predicted result is good enough
	if (PinPulled && (Holding || AutoPulled) && Good)
	{
		Cmd->Buttons &= ~(IN_ATTACK | IN_ATTACK2);
		AutoReleased = true;
		AutoPulled = false;
	}

	const bool Releasing = PinPulled && !(Cmd->Buttons & (IN_ATTACK | IN_ATTACK2));

	// the "else if" in ItemPostFrame: not on the command that pulls/holds the pin
	const bool ThrowsNow = !Releasing && !PinPulled && ThrowTime > 0.f && ThrowTime < Curtime;
	if (!ThrowsNow) return;

	// this command spawns the nade (LeadTicks is 0, so the preview is exact)
	if ((StraightKey || (StraightAuto && AutoReleased)) && Setup.YawCorrection != 0.f)
	{
		const float OldYaw = Cmd->ViewAngles.Y;
		Cmd->ViewAngles.Y += Setup.YawCorrection;
		Cmd->ViewAngles.Clamp();
		FixMovement(Cmd, OldYaw);
	}

	if (ThrowTime != SavedThrowTime)
	{
		SavedThrowTime = ThrowTime;
		if (Settings.KeepAfterThrow)
			Thrown.push_back(Preview);
		Clear();
	}
}

bool NadePred::ShouldAutoRelease(CEntity* pLocal, NadeType Type, const Trajectory& Path) const
{
	if (!Path.Detonates || Path.Points.empty()) return false;

	const auto& A = GetConfig()->NadePred.AutoRelease;
	const Vector& Pos = Path.Points.back();

	// fire: burning close enough to someone
	if (A.Distance && Type == NadeType::Molotov && NadeOutcome::ClosestEnemy(pLocal, Pos) <= A.MaxDistance)
		return true;

	switch (Type)
	{
	case NadeType::HE:
		if (A.Damage)
		{
			bool Kills = false;
			const float Damage = NadeOutcome::MaxHEDamage(pLocal, Pos, Kills);
			if (static_cast<int>(Damage) >= A.MinDamage || (A.Lethal && Kills && Damage > 0.f))
				return true;
		}
		break;

	case NadeType::Flash:
		if (A.Flash && NadeOutcome::MaxFlashDuration(pLocal, Pos) >= A.MinFlashTime)
			return true;
		break;

	case NadeType::Smoke:
		if (A.Extinguish && NadeOutcome::ExtinguishesFire(Pos))
			return true;
		break;

	default:
		break;
	}

	return false;
}

// CBaseEntity::PhysicsToss + CBaseCSGrenadeProjectile::ResolveFlyCollisionCustom
void NadePred::Simulate(CEntity* pLocal, NadeType Type, const Vector& Src, const Vector& Velocity, Trajectory& Out,
	float Flown, CEntity* Thrower)
{
	Out = Trajectory{};

	const float Dt = GetInterfaces()->GlobalVars->IntervalPerTick;
	if (Dt <= 0.f) return;

	const float Gravity = GrenadeGravity * GetGravity();
	const float MinDetonateCos = std::cos(30.f * 3.14159265f / 180.f); // weapon_molotov_maxdetonateslope

	// How each type decides to go off:
	//   fixed fuse (HE/flash/molotov): DangerSoundThink every 0.2s, detonate once time > fuse
	//   rest check (smoke/decoy):      first check at FirstThink, then every 0.2s until speed <= RestSpeed
	bool FixedFuse = true;
	float Fuse = 1.5f;
	float FirstThink = 0.f;
	float RestSpeed = 0.f;

	switch (Type)
	{
	case NadeType::HE:
	case NadeType::Flash:   Fuse = 1.5f; break;
	case NadeType::Molotov: Fuse = 2.0f; break; // molotov_throw_detonate_time
	case NadeType::Smoke:   FixedFuse = false; FirstThink = 1.5f; RestSpeed = 0.1f; break;
	case NadeType::Decoy:   FixedFuse = false; FirstThink = 2.0f; RestSpeed = 0.2f; break;
	default: return;
	}

	// already in the air this long: the fuse / first rest check is that much closer
	Fuse -= Flown;
	FirstThink = FirstThink > Flown ? FirstThink - Flown : 0.f;

	auto AddPoint = [&Out](const Vector& P, float T) { Out.Points.push_back(P); Out.Times.push_back(T); };
	auto AddBounce = [&Out](const Vector& P, float T) { Out.Bounces.push_back(P); Out.BounceTimes.push_back(T); };

	NadeState State;
	State.Thrower = Thrower ? Thrower : pLocal;

	Vector Pos = Src;
	Vector Vel = Velocity;
	bool Resting = false;
	int NumBounces = 0;
	bool DetonateNow = false;

	int NextThinkTick = TimeToTicks(FirstThink, Dt);
	const int MaxTicks = TimeToTicks(MaxSimTime, Dt);

	Out.EndTime = MaxSimTime;
	AddPoint(Pos, 0.f);

	for (int Tick = 0; Tick < MaxTicks; ++Tick)
	{
		const float Time = Tick * Dt;
		const float EndOfTick = Time + Dt;

		// ---- PhysicsCheckWater ----
		const bool WasInWater = NadeState::InWater(Pos);

		// ---- PhysicsRunThink ----
		if (Tick >= NextThinkTick)
		{
			bool Detonate = DetonateNow;

			if (!Detonate)
			{
				if (FixedFuse)
					Detonate = Time > Fuse;
				else
					Detonate = std::sqrt(Vel.LengthSqr()) <= RestSpeed;
			}

			if (Detonate)
			{
				Out.Detonates = true;
				Out.EndTime = Time;
				return;
			}

			NextThinkTick = TimeToTicks(Time + ThinkInterval, Dt);

			// DangerSoundThink halves the speed while in water
			if (FixedFuse && WasInWater)
				Vel *= 0.5f;
		}

		// lying still on the ground: PhysicsToss returns early
		if (Resting)
			continue;

		// ---- PhysicsAddGravityMove ----
		Vector Move;
		Move.X = Vel.X * Dt;
		Move.Y = Vel.Y * Dt;

		const float NewZ = Vel.Z - Gravity * Dt;
		Move.Z = ((Vel.Z + NewZ) * 0.5f) * Dt;
		Vel.Z = NewZ;

		// ---- PhysicsPushEntity ----
		CGameTrace Trace;
		State.Push(Pos, Move, Trace);

		if (Trace.Fraction < 1.f)
		{
			const float HitTime = Time + Trace.Fraction * Dt;

			// ---- touch (PhysicsImpact) ----
			if (Type == NadeType::Molotov && MolotovDetonatesOnTouch(Trace, MinDetonateCos))
			{
				AddPoint(Pos, HitTime);
				AddBounce(Pos, HitTime);
				Out.Detonates = true;
				Out.EndTime = HitTime;
				return;
			}

			// ---- ResolveFlyCollisionCustom ----
			CEntity* Hit = Trace.Ent;
			const int HitId = GetClassId(Hit);
			const bool HitWorld = HitId == CClientClass::CWorld;
			const bool HitPlayer = HitId == CClientClass::CCSPlayer;
			const bool HitHostage = HitId == CClientClass::CHostage;

			if (HitId == CClientClass::CChicken)
			{
				// chicken takes 10 damage and dies; the nade keeps its speed and flies on
				State.Ignore.push_back(Hit);
			}
			else if (HitId == CClientClass::CBreakableSurface)
			{
				// func_breakable_surf: any hit shatters it (TraceAttack -> Die, health = 0),
				// the nade loses 60% of its speed and passes through
				Vel *= 0.4f;
				State.Ignore.push_back(Hit);
			}
			else if (Hit && !HitWorld && Hit == State.LastHit && (HitPlayer || HitHostage))
			{
				// same player twice in a row: grenade becomes debris (only collides with the world now)
				State.Group = GROUP_DEBRIS;
			}
			else
			{
				if (Hit) State.LastHit = Hit;

				const float SurfaceElasticity = HitPlayer ? 0.3f : 1.f;
				const float TotalElasticity = Clamp(GrenadeElasticity * SurfaceElasticity, 0.f, 0.9f);

				const Vector Normal = Trace.Plane.Normal;
				Vector NewVel = ClipVelocity(Vel, Normal, 2.f) * TotalElasticity;
				const float SpeedSqr = NewVel.LengthSqr();

				const bool FloorLike = Normal.Z > 0.7f || (Normal.Z > 0.1f && SpeedSqr < SleepSpeedSqr);

				if (FloorLike)
				{
					// hard head-on hit into the floor gets extra damping
					if (SpeedSqr > HardHitSpeedSqr)
					{
						const float AlongDist = Dot(Normalized(NewVel), Normal);
						if (AlongDist > 0.5f)
							NewVel *= (1.f - AlongDist) + 0.5f;
					}

					Vel = NewVel;

					if (SpeedSqr < SleepSpeedSqr)
					{
						Vel = Vector{ 0.f, 0.f, 0.f };
						Resting = true;
					}
				}
				else
				{
					Vel = NewVel;
				}

				AddBounce(Pos, HitTime);

				// use the rest of this tick moving along the new velocity
				if (!Resting)
				{
					AddPoint(Pos, HitTime);

					CGameTrace Trace2;
					State.Push(Pos, Vel * ((1.f - Trace.Fraction) * Dt), Trace2);

					// the second push touches things too
					if (Type == NadeType::Molotov && MolotovDetonatesOnTouch(Trace2, MinDetonateCos))
					{
						AddPoint(Pos, EndOfTick);
						AddBounce(Pos, EndOfTick);
						Out.Detonates = true;
						Out.EndTime = EndOfTick;
						return;
					}
				}

				// failsafe: detonate on the next think after 20 bounces
				if (NumBounces > MaxBounces)
				{
					Vel = Vector{ 0.f, 0.f, 0.f };
					Resting = true;
					DetonateNow = true;
					NextThinkTick = Tick + 1;
				}
				else
				{
					++NumBounces;
				}
			}
		}

		// ---- PhysicsCheckWaterTransition: entering water halves vertical speed ----
		if (!WasInWater && NadeState::InWater(Pos))
			Vel.Z *= 0.5f;

		AddPoint(Pos, EndOfTick);
	}
}

// Draws the part of the path at or after HideBefore (seconds since the throw)
void NadePred::Draw(const Trajectory& Path, float HideBefore, const float* Color) const
{
	if (Path.Points.size() < 2) return;

	auto Overlay = GetInterfaces()->DebugOverlay;
	auto Surface = GetInterfaces()->Surface;

	// ScreenPosition returns non-zero when the point is behind the camera
	auto ToScreen = [Overlay](const Vector& World, Vector& Screen) { return Overlay->ScreenPosition(World, Screen) == 0; };

	auto SetColor = [Surface](const float* C)
	{
		Surface->DrawSetColor(static_cast<int>(C[0] * 255.f), static_cast<int>(C[1] * 255.f),
			static_cast<int>(C[2] * 255.f), static_cast<int>(C[3] * 255.f));
	};

	const auto& Settings = GetConfig()->NadePred;

	SetColor(Color ? Color : Settings.PathColor);
	for (size_t I = 1; I < Path.Points.size(); ++I)
	{
		const float T0 = Path.Times[I - 1];
		const float T1 = Path.Times[I];

		if (T1 < HideBefore) continue; // already erased

		// segment that is partly erased: start it where the eraser currently is
		Vector Start = Path.Points[I - 1];
		if (T0 < HideBefore && T1 > T0)
			Start = Lerp((HideBefore - T0) / (T1 - T0), Path.Points[I - 1], Path.Points[I]);

		Vector A, B;
		if (ToScreen(Start, A) && ToScreen(Path.Points[I], B))
			Surface->DrawLine(static_cast<int>(A.X), static_cast<int>(A.Y),
				static_cast<int>(B.X), static_cast<int>(B.Y));
	}

	// bounce points
	SetColor(Settings.BounceColor);
	for (size_t I = 0; Settings.ShowBounces && I < Path.Bounces.size(); ++I)
	{
		if (Path.BounceTimes[I] < HideBefore) continue;

		Vector Screen;
		if (!ToScreen(Path.Bounces[I], Screen)) continue;

		const int X = static_cast<int>(Screen.X), Y = static_cast<int>(Screen.Y);
		Surface->DrawOutlinedRect(X - 2, Y - 2, X + 3, Y + 3);
	}

	// end point: red if it goes off there, grey if the simulation timed out
	Vector End;
	if (ToScreen(Path.Points.back(), End))
	{
		if (Path.Detonates) SetColor(Settings.DetonateColor);
		else                Surface->DrawSetColor(150, 150, 150, 255);

		const int X = static_cast<int>(End.X), Y = static_cast<int>(End.Y);
		Surface->DrawFilledRect(X - 3, Y - 3, X + 4, Y + 4);
	}
}

void NadePred::OnPaintTraverse()
{
	const auto& Settings = GetConfig()->NadePred;
	if (!Keybinds::IsOn(Settings))
	{
		Thrown.clear();
		return;
	}

	// RealTime: wall clock, same one used when the path was saved
	const float Now = GetInterfaces()->GlobalVars->RealTime;

	// thrown nades: erase the path TrailDelay seconds behind the nade,
	// and drop it once the eraser has passed the detonation point
	for (size_t I = 0; I < Thrown.size();)
	{
		const float Elapsed = Now - Thrown[I].StartTime;
		const float HideBefore = Elapsed - Settings.TrailDelay;

		if (Elapsed < 0.f || HideBefore > Thrown[I].EndTime)
		{
			Thrown.erase(Thrown.begin() + I);
			continue;
		}

		Draw(Thrown[I], HideBefore);
		++I;
	}

	if (HasPreview)
		Draw(Preview, -1.f);

	if (Settings.EnemyNades)
		if (auto pLocal = CEntity::GetLocalPlayer())
			DrawEnemyNades(pLocal);
}

// Enemies' nades in the air: simulated from where they are now with their networked velocity
// (CBaseGrenade::m_vecVelocity), the fuse shortened by how long they've been seen flying.
void NadePred::DrawEnemyNades(CEntity* pLocal)
{
	auto I = GetInterfaces();
	const float Now = I->GlobalVars->RealTime;
	const int Highest = I->EntityList->GetHighestEntityIndex();

	std::unordered_map<const void*, float> Seen;
	for (int Index = I->GlobalVars->MaxClients + 1; Index <= Highest; ++Index)
	{
		CEntity* Nade = I->EntityList->GetClientEntity(Index);
		if (!Nade || Nade->IsDormant()) continue;

		auto Class = Nade->GetClientClass();
		if (!Class) continue;

		NadeType Type = NadeType::None;
		switch (Class->ClassID)
		{
		case CClientClass::CMolotovProjectile:      Type = NadeType::Molotov; break;
		case CClientClass::CSmokeGrenadeProjectile: Type = NadeType::Smoke; break;
		case CClientClass::CDecoyProjectile:        Type = NadeType::Decoy; break;
		case CClientClass::CBaseCSGrenadeProjectile:
		{
			// HE and flash share the class: tell them apart by the model
			const void* Model = Nade->GetModel();
			const char* Name = Model ? I->ModelInfo->GetModelName(Model) : nullptr;
			Type = Name && std::strstr(Name, "flash") ? NadeType::Flash : NadeType::HE;
			break;
		}
		default: continue;
		}

		CEntity* Thrower = I->EntityList->GetClientEntityFromHandle(Nade->GrenadeThrower());
		if (!Thrower || Thrower->GetTeam() == pLocal->GetTeam()) continue;

		const auto It = FirstSeen.find(Nade);
		const float Since = It != FirstSeen.end() ? It->second : Now;
		Seen[Nade] = Since;

		const Vector Velocity = Nade->GrenadeVelocity();
		if (Velocity.LengthSqr() < 1.f) continue;   // landed: smoke / decoy at rest

		Trajectory Path;
		Simulate(pLocal, Type, Nade->GetAbsOrigin(), Velocity, Path, Now - Since, Thrower);
		if (Path.Points.size() < 2) continue;
		Draw(Path, -1.f, GetConfig()->NadePred.EnemyColor);
	}
	FirstSeen = std::move(Seen);
}
