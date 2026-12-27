#include "Backtrack.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Utility/Math/Geometry.h>

namespace
{
	// player_lagcompensation.cpp
	constexpr float TeleportDistanceSqr = 64.f * 64.f;
	constexpr float MaxTimeWindow = 0.2f;   // fabs(deltaTime) > 0.2f -> current position is used
	constexpr float KeepSeconds = 1.f;      // records are only useful for a short while
	constexpr int HitboxBoneMask = 0x00000100;

	// ICvar::FindVar = 15, ConVar::GetFloat = 12
	float CvarFloat(const char* Name, float Fallback)
	{
		auto Cvar = GetInterfaces()->ConVar;
		if (auto Var = GetMemory()->Call<void*>(Cvar, 15, Name))
			return GetMemory()->Call<float>(Var, 12);
		return Fallback;
	}

	float TicksToTime(int Ticks)
	{
		return Ticks * GetInterfaces()->GlobalVars->IntervalPerTick;
	}

	// players don't stop the wall check
	class WorldOnlyFilter : public ITraceFilter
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

	constexpr int HitGroupGeneric = 0;
	constexpr int HitGroupGear = 10;

	bool IsEnemy(CEntity* pLocal, CEntity* Entity)
	{
		if (!Entity || Entity == pLocal || Entity->IsDormant() || !Entity->IsAlive()) return false;
		const int Team = Entity->GetTeam();
		return Team >= 2 && Team != pLocal->GetTeam();
	}
}

Backtrack* GetBacktrack()
{
	static Backtrack GBacktrack{};
	return &GBacktrack;
}

void Backtrack::Clear()
{
	for (auto& List : Records) List.clear();
}

// gameinterface.cpp (server side of m_fLerpTime): max(cl_interp, cl_interp_ratio / cl_updaterate)
float Backtrack::GetLerp() const
{
	float UpdateRate = CvarFloat("cl_updaterate", 64.f);
	UpdateRate = std::clamp(UpdateRate, CvarFloat("sv_minupdaterate", 1.f), CvarFloat("sv_maxupdaterate", 128.f));
	if (UpdateRate <= 0.f) UpdateRate = 64.f;

	float Ratio = CvarFloat("cl_interp_ratio", 2.f);
	if (Ratio == 0.f) Ratio = 1.f;

	const float MinRatio = CvarFloat("sv_client_min_interp_ratio", 1.f);
	const float MaxRatio = CvarFloat("sv_client_max_interp_ratio", 5.f);
	if (MinRatio != -1.f)
		Ratio = std::clamp(Ratio, MinRatio, MaxRatio);

	return std::max(CvarFloat("cl_interp", 0.1f), Ratio / UpdateRate);
}

// gpGlobals->curtime on the server when it runs this command
float Backtrack::ServerTime() const
{
	auto pLocal = CEntity::GetLocalPlayer();
	return pLocal ? TicksToTime(pLocal->GetTickBase()) : GetInterfaces()->GlobalVars->CurrentTime;
}

// CLagCompensationManager::StartLagCompensation's checks for the tick_count we would send
Backtrack::RecordTiming Backtrack::GetRecordTiming(bool UseHistory) const
{
	auto I = GetInterfaces();
	const float Lerp = GetLerp();
	const float MaxUnlag = CvarFloat("sv_maxunlag", 0.2f);

	float Correct = Lerp;
	if (auto Channel = I->Engine->GetNetChannelInfo())
		Correct += Channel->GetLatency(INetChannelInfo::FLOW_OUTGOING);

	return { I->GlobalVars->IntervalPerTick, ServerTime(), Lerp, MaxUnlag, std::clamp(Correct, 0.f, MaxUnlag),
		UseHistory ? GetConfig()->Aim.Backtrack.MaxTime + Lerp : std::numeric_limits<float>::infinity() };
}

bool Backtrack::RecordTiming::IsValid(float SimulationTime) const
{
	// flTargetTime = TICKS_TO_TIME(cmd->tick_count) - m_fLerpTime
	const float TargetTime = static_cast<int>(0.5f + (SimulationTime + Lerp) / Interval) * Interval - Lerp;

	const float Delta = Correct - (Curtime - TargetTime);
	if (std::fabs(Delta) > MaxTimeWindow) return false;

	// RecordDataIntoTrack drops records older than (int)(curtime - sv_maxunlag)
	if (SimulationTime < static_cast<float>(static_cast<int>(Curtime - MaxUnlag))) return false;

	// the user's own limit
	return Curtime - SimulationTime <= HistoryLimit;
}

int Backtrack::RecordTiming::TickCountFor(const Record& R) const
{
	return static_cast<int>(0.5f + (R.SimulationTime + Lerp) / Interval);
}

void Backtrack::Update()
{
	TickChosen = false;

	// the ragebot aims at these records too (only the newest one without backtrack)
	if (!GetConfig()->Aim.Backtrack.Enabled && !GetConfig()->Aim.Rage.Enabled)
	{
		Clear();
		return;
	}

	auto I = GetInterfaces();
	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	const float Now = ServerTime();

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		auto& List = Records[Index];
		auto Entity = I->EntityList->GetClientEntity(Index);

		if (!IsEnemy(pLocal, Entity))
		{
			List.clear();
			continue;
		}

		const float SimTime = Entity->GetSimulationTime();

		// a new update from the server (RecordDataIntoTrack: only newer simulation times)
		if (List.empty() || SimTime > List.front().SimulationTime)
		{
			// m_vecOrigin is what the server sent with this update; GetAbsOrigin() is the
			// interpolated position the client draws, which trails behind it
			const Vector Origin = Entity->GetNetworkOrigin();

			// BacktrackEntity stops at a jump of more than 64 units: older records can't be reached
			if (!List.empty() && (Origin - List.front().Origin).LengthSqr() > TeleportDistanceSqr)
				List.clear();

			Record& New = List.emplace_front();
			New.SimulationTime = SimTime;
			New.Origin = Origin;
			New.Head = Origin + Entity->GetViewOffset();
			New.Model = Entity->GetModel();

			// the client's bones are posed at the interpolated origin: shift them to the networked one
			auto Header = New.Model ? I->ModelInfo->GetStudioModel(New.Model) : nullptr;
			auto Set = Header ? Header->HitboxSet(0) : nullptr;
			if (!Set || !Entity->SetupBones(New.Bones.data(), static_cast<int>(New.Bones.size()), SimTime, HitboxBoneMask))
			{
				List.pop_front();
			}
			else
			{
				const Vector Shift = Origin - Entity->GetAbsOrigin();
				std::array<bool, 128> Shifted{};
				for (int Hitbox = 0; Hitbox < Set->NumHitboxes; ++Hitbox)
				{
					const int BoneIndex = Set->Hitbox(Hitbox)->Bone;
					if (BoneIndex < 0 || BoneIndex >= static_cast<int>(New.Bones.size()) || Shifted[BoneIndex]) continue;
					Shifted[BoneIndex] = true;
					auto& Bone = New.Bones[BoneIndex];
					Bone.m_flMatVal[0][3] += Shift.X;
					Bone.m_flMatVal[1][3] += Shift.Y;
					Bone.m_flMatVal[2][3] += Shift.Z;
				}
			}
		}
		else if (SimTime < List.front().SimulationTime)
		{
			// simulation time went backwards (respawn, reconnect)
			List.clear();
			continue;
		}

		while (!List.empty() && Now - List.back().SimulationTime > KeepSeconds)
			List.pop_back();
	}
}

void Backtrack::OnCreateMove(CUserCmd* Cmd)
{
	const auto& Settings = GetConfig()->Aim.Backtrack;
	if (!Keybinds::IsOn(Settings) || TickChosen || !(Cmd->Buttons & IN_ATTACK)) return;

	auto I = GetInterfaces();
	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	auto Weapon = pLocal->GetActiveWeapon();
	if (!Weapon) return;

	switch (Weapon->GetWeaponType())
	{
	case WEAPONTYPE_PISTOL:
	case WEAPONTYPE_SUBMACHINEGUN:
	case WEAPONTYPE_RIFLE:
	case WEAPONTYPE_SHOTGUN:
	case WEAPONTYPE_SNIPER_RIFLE:
	case WEAPONTYPE_MACHINEGUN:
	case WEAPONTYPE_KNIFE:
	case WEAPONTYPE_TASER:
		break;
	default:
		return;
	}

	// where the bullet goes: view angles + recoil (weapon_recoil_scale 2)
	const Vector Eye = pLocal->GetAbsOrigin() + pLocal->GetViewOffset();
	const Vector Aim = Cmd->ViewAngles + pLocal->GetAimPunch() * 2.f;

	float BestAngle = std::numeric_limits<float>::max();
	const Record* Best = nullptr;
	bool BestIsNewest = true;
	const RecordTiming Timing = GetRecordTiming(true);

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		const auto& List = Records[Index];

		for (size_t R = 0; R < List.size(); ++R)
		{
			if (!Timing.IsValid(List[R].SimulationTime)) continue;

			const float Angle = Geometry::AngleTo(Eye, Aim, List[R].Head);
			if (Angle < BestAngle)
			{
				BestAngle = Angle;
				Best = &List[R];
				BestIsNewest = R == 0;
			}
		}
	}

	// the newest update is what the server uses anyway
	if (!Best || BestIsNewest) return;

	Cmd->TickCount = Timing.TickCountFor(*Best);
}

void Backtrack::OnPaintTraverse()
{
	const auto& Settings = GetConfig()->Aim.Backtrack;
	if (!Keybinds::IsOn(Settings) || !Settings.Draw) return;

	auto I = GetInterfaces();
	if (!I->Engine->IsInGame()) return;
	const RecordTiming Timing = GetRecordTiming(true);

	I->Surface->DrawSetColor(static_cast<int>(Settings.Color[0] * 255.f), static_cast<int>(Settings.Color[1] * 255.f),
		static_cast<int>(Settings.Color[2] * 255.f), static_cast<int>(Settings.Color[3] * 255.f));

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		const auto& List = Records[Index];

		// skip the newest one: that is where the player is drawn anyway
		for (size_t R = 1; R < List.size(); ++R)
		{
			if (!Timing.IsValid(List[R].SimulationTime)) continue;

			Vector Screen;
			if (I->DebugOverlay->ScreenPosition(List[R].Head, Screen)) continue;

			const int X = static_cast<int>(Screen.X), Y = static_cast<int>(Screen.Y);
			I->Surface->DrawFilledRect(X - 1, Y - 1, X + 2, Y + 2);
		}
	}
}

bool Backtrack::TraceRecords(const Vector& Eye, const Vector& Direction, float Range, int& OutTickCount)
{
	if (!Keybinds::IsOn(GetConfig()->Aim.Backtrack)) return false;

	auto I = GetInterfaces();

	float BestT = Range;
	const Record* Best = nullptr;
	const RecordTiming Timing = GetRecordTiming(true);

	for (int Index = 1; Index <= std::min(I->GlobalVars->MaxClients, 64); ++Index)
	{
		for (const Record& R : Records[Index])
		{
			if (!R.Model || !Timing.IsValid(R.SimulationTime)) continue;

			auto Hdr = I->ModelInfo->GetStudioModel(R.Model);
			auto Set = Hdr ? Hdr->HitboxSet(0) : nullptr;
			if (!Set) continue;

			for (int H = 0; H < Set->NumHitboxes; ++H)
			{
				const mstudiobbox_t* Box = Set->Hitbox(H);

				// same hit groups the trigger bot accepts
				if (Box->Group == HitGroupGeneric || Box->Group == HitGroupGear) continue;
				if (Box->CapsuleRadius <= 0.f || Box->Bone < 0 || Box->Bone >= 128) continue;

				const Vector A = Geometry::Transform(Box->BBMin, R.Bones[Box->Bone]);
				const Vector B = Geometry::Transform(Box->BBMax, R.Bones[Box->Bone]);

				const float T = Geometry::RayCapsule(Eye, Direction, BestT, A, B, Box->CapsuleRadius);
				if (T >= 0.f && T < BestT)
				{
					BestT = T;
					Best = &R;
				}
			}
		}
	}

	if (!Best) return false;

	// nothing solid between the eye and the hit
	{
		Ray TraceRay;
		TraceRay.Init(Eye, Eye + Direction * BestT);
		WorldOnlyFilter Filter;
		CGameTrace Trace;
		I->Trace->TraceRay(TraceRay, MASK_SHOT, &Filter, &Trace);
		if (Trace.Fraction < 1.f) return false;
	}

	OutTickCount = Timing.TickCountFor(*Best);
	TickChosen = true;
	return true;
}
