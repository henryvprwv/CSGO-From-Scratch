#include "AutoDefuse.h"

#include <algorithm>
#include <cmath>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CClientClass.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/bspflags.h>
#include <Utility/Math/Geometry.h>

AutoDefuse* GetAutoDefuse()
{
	static AutoDefuse G{};
	return &G;
}

namespace
{
	CEntity* FindPlantedBomb()
	{
		auto I = GetInterfaces();
		const int Highest = I->EntityList->GetHighestEntityIndex();
		for (int Index = I->GlobalVars->MaxClients + 1; Index <= Highest; ++Index)
		{
			CEntity* E = I->EntityList->GetClientEntity(Index);
			if (!E || E->IsDormant()) continue;
			auto Class = E->GetClientClass();
			if (Class && Class->ClassID == CClientClass::CPlantedC4 && E->C4Ticking() && !E->C4Defused())
				return E;
		}
		return nullptr;
	}

	Vector Forward(const Vector& Angles)
	{
		const float P = Angles.X * Geometry::Deg2Rad, Y = Angles.Y * Geometry::Deg2Rad;
		return { std::cos(P) * std::cos(Y), std::cos(P) * std::sin(Y), -std::sin(P) };
	}

	void FixMovement(CUserCmd* Cmd, float OldYaw)
	{
		const float Old = OldYaw * Geometry::Deg2Rad;
		const float New = Cmd->ViewAngles.Y * Geometry::Deg2Rad;

		const float WorldX = Cmd->ForwardMove * std::cos(Old) + Cmd->SideMove * std::sin(Old);
		const float WorldY = Cmd->ForwardMove * std::sin(Old) - Cmd->SideMove * std::cos(Old);

		Cmd->ForwardMove = std::clamp(WorldX * std::cos(New) + WorldY * std::sin(New), -450.f, 450.f);
		Cmd->SideMove = std::clamp(WorldX * std::sin(New) - WorldY * std::cos(New), -450.f, 450.f);
	}

	// UseByPlayerNow's line of sight check past 36 units (MASK_VISIBLE, players don't block)
	bool InSight(const Vector& Eye, const Vector& Pos)
	{
		struct WorldOnly : ITraceFilter
		{
			bool ShouldHitEntity(CEntity* Entity, int) override
			{
				if (!Entity) return false;
				const int Index = Entity->GetIndex();
				return Index < 1 || Index > GetInterfaces()->GlobalVars->MaxClients;
			}
			TraceType_t GetTraceType() const override { return TRACE_EVERYTHING; }
		} Filter;

		Ray R;
		R.Init(Eye, Pos);
		CGameTrace Trace;
		GetInterfaces()->Trace->TraceRay(R, MASK_VISIBLE, &Filter, &Trace);
		return Trace.Fraction >= 0.98f;
	}
}

void AutoDefuse::OnCreateMove(CUserCmd* Cmd)
{
	const auto& S = GetConfig()->Misc;
	if (!Keybinds::IsOn(S.AutoDefuse, S.AutoDefuseBind)) return;

	CEntity* Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive() || Local->GetTeam() != 3) return;

	CEntity* Bomb = FindPlantedBomb();
	if (!Bomb) return;

	const bool Defusing = Local->IsDefusing();
	if (!Defusing && !(Local->GetFlags() & FL_ONGROUND)) return;

	const Vector Eye = Local->GetEyePosition();
	const Vector Pos = Bomb->GetAbsOrigin() + Vector{ 0.f, 0.f, 3.f };
	const float Dist2D = std::hypot(Pos.X - Eye.X, Pos.Y - Eye.Y);
	if (Dist2D > 61.f) return;                              // 62 on the server, a little margin
	if (Dist2D > 36.f && !InSight(Eye, Pos)) return;

	if (!Defusing && S.DefuseOnlyInTime)
	{
		const float Interval = GetInterfaces()->GlobalVars->IntervalPerTick;
		const float Curtime = GetEnginePrediction()->IsActive() ? GetEnginePrediction()->GetCurtime() : Local->GetTickBase() * Interval;
		const float Needed = Local->HasDefuser() ? 5.f : 10.f;
		if (Bomb->C4Blow() - Curtime < Needed) return;
	}

	Cmd->Buttons |= IN_USE;

	const Vector ToBomb = Geometry::Normalized(Pos - Eye);

	// Already defusing and shooting: a shot inside the cone that keeps the defuse going keeps its angles.
	if (Defusing && (Cmd->Buttons & IN_ATTACK) && Geometry::Dot(Forward(Cmd->ViewAngles), ToBomb) > 0.55f)
		return;

	// otherwise the command looks at the bomb (a shot would go into the floor: not this tick)
	Cmd->Buttons &= ~IN_ATTACK;
	const float OldYaw = Cmd->ViewAngles.Y;
	Cmd->ViewAngles = Geometry::SanitizeAngles((Pos - Eye).ToAngle());
	FixMovement(Cmd, OldYaw);
}
