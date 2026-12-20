#include "ShotLog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>

#include <ImGui/imgui.h>

#include <Core/Config/Config.h>
#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IGameEvent.h>
#include <Utility/Math/Geometry.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace
{
	constexpr double NotRegisteredAfter = 1.5;   // seconds without weapon_fire (ping included)
	constexpr double LineLife = 7.0;
	constexpr std::size_t MaxLines = 10;

	constexpr std::uint32_t Green = IM_COL32(120, 230, 120, 255);
	constexpr std::uint32_t Red = IM_COL32(255, 110, 110, 255);
	constexpr std::uint32_t Orange = IM_COL32(255, 180, 90, 255);
	constexpr std::uint32_t Grey = IM_COL32(200, 200, 200, 255);

	const char* GroupName(int Group)
	{
		switch (Group)
		{
		case 1: return "head";
		case 2: return "chest";
		case 3: return "stomach";
		case 4: return "left arm";
		case 5: return "right arm";
		case 6: return "left leg";
		case 7: return "right leg";
		case 8: return "neck";
		default: return "body";
		}
	}

	std::string PlayerName(int Index)
	{
		PlayerInfo Info{};
		if (Index > 0 && GetInterfaces()->Engine->GetPlayerInfo(Index, &Info))
		{
			Info.Name[sizeof(Info.Name) - 1] = 0;
			return Info.Name;
		}
		return "player " + std::to_string(Index);
	}

	double Now()
	{
		return GetTickCount64() / 1000.0;
	}

	int LocalIndex()
	{
		return GetInterfaces()->Engine->GetLocalPlayer();
	}

	int EventPlayer(IGameEvent* Event, const char* Key)
	{
		return GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt(Key));
	}
}

ShotLog* GetShotLog()
{
	static ShotLog GShotLog{};
	return &GShotLog;
}

void ShotLog::Prepare(int Target, const Vector& Eye, const Vector& AimPoint, int HitGroup, float Damage,
	int HitChance, int BacktrackTicks, const Backtrack::Record& Record)
{
	if (!GetConfig()->Aim.Rage.ShotLog) return;

	Shot S;
	S.Target = Target;
	S.Eye = Eye;
	S.AimPoint = AimPoint;
	S.HitGroup = HitGroup;
	S.Damage = Damage;
	S.HitChance = HitChance;
	S.BacktrackTicks = BacktrackTicks;
	S.FiredAt = Now();

	// the hitboxes as they were in the record we aimed at
	auto Hdr = Record.Model ? GetInterfaces()->ModelInfo->GetStudioModel(Record.Model) : nullptr;
	auto Set = Hdr ? Hdr->HitboxSet(0) : nullptr;
	if (Set)
	{
		for (int H = 0; H < Set->NumHitboxes && S.CapsuleCount < static_cast<int>(S.Capsules.size()); ++H)
		{
			const mstudiobbox_t* Box = Set->Hitbox(H);
			if (Box->CapsuleRadius <= 0.f || Box->Bone < 0 || Box->Bone >= 128) continue;

			const matrix3x4_t& Bone = Record.Bones[Box->Bone];
			S.Capsules[S.CapsuleCount++] = { Geometry::Transform(Box->BBMin, Bone), Geometry::Transform(Box->BBMax, Bone),
				Box->CapsuleRadius, Box->Group };
		}
	}

	Pending = S;
	HasPending = true;
}

void ShotLog::Commit(bool Attacked)
{
	if (HasPending && Attacked)
	{
		Waiting.push_back(Pending);
		if (Waiting.size() > 16) Waiting.pop_front();
	}
	HasPending = false;
}

void ShotLog::OnEvent(IGameEvent* Event)
{
	if (!GetConfig()->Aim.Rage.ShotLog) return;

	const char* Name = Event->GetName();
	const int Local = LocalIndex();

	if (!std::strcmp(Name, "weapon_fire"))
	{
		if (EventPlayer(Event, "userid") == Local) ++Fires;
	}
	else if (!std::strcmp(Name, "bullet_impact"))
	{
		if (EventPlayer(Event, "userid") == Local)
			Impacts.push_back({ Event->GetFloat("x"), Event->GetFloat("y"), Event->GetFloat("z") });
	}
	else if (!std::strcmp(Name, "player_hurt"))
	{
		if (EventPlayer(Event, "attacker") == Local)
			Hurts.push_back({ EventPlayer(Event, "userid"), Event->GetInt("hitgroup"), Event->GetInt("dmg_health"), Event->GetInt("health") });
	}
}

namespace
{
	// ConVar::GetString: m_pParent->m_Value.m_pszString. The number values are xor'd in CS:GO, the
	// string isn't.
	std::string CvarString(const char* Name)
	{
		auto Cvar = GetInterfaces()->ConVar;
		ConVar* Var = Cvar ? Cvar->FindVar(Name) : nullptr;
		return Var ? Var->GetString() : "";
	}

	std::string Quoted(const std::string& S)
	{
		std::string Out;
		for (char C : S)
			if (C != '"' && C != ';' && C != '\n') Out += C;
		return "\"" + Out + "\"";
	}
}

void ShotLog::UpdateConsoleFilter()
{
	const bool Want = GetConfig()->Aim.Rage.ConsoleOnlyLogs;
	if (Want == FilterOn) return;

	auto Engine = GetInterfaces()->Engine;
	if (Want)
	{
		OldFilterEnable = CvarString("con_filter_enable");
		OldFilterText = CvarString("con_filter_text");
		if (OldFilterEnable.empty()) OldFilterEnable = "0";
		Engine->ClientCmdUnrestricted("con_filter_enable 1; con_filter_text \"[KING]\"");
		FilterOn = true;
	}
	else
		RestoreConsoleFilter();
}

void ShotLog::RestoreConsoleFilter()
{
	if (!FilterOn) return;
	FilterOn = false;

	const std::string Cmd = "con_filter_enable " + Quoted(OldFilterEnable) + "; con_filter_text " + Quoted(OldFilterText);
	GetInterfaces()->Engine->ClientCmdUnrestricted(Cmd.c_str());
}

void ShotLog::Update()
{
	UpdateConsoleFilter();

	const auto& Settings = GetConfig()->Aim.Rage;
	if (!Settings.ShotLog || !GetInterfaces()->Engine->IsInGame())
	{
		Clear();
		return;
	}

	// this frame's events belong to the oldest shot still waiting (one weapon_fire per shot;
	// a shotgun's pellets come under the one weapon_fire)
	if (Fires > 0)
	{
		for (int N = 0; N < Fires && !Waiting.empty(); ++N)
		{
			const Shot S = Waiting.front();
			Waiting.pop_front();
			// with several shots in one tick, the events can't be told apart: all go to the first
			if (N == 0) Resolve(S);
		}
	}
	else if (!Hurts.empty() || !Impacts.empty())
	{
		// impacts / damage with no shot of ours to match (trigger bot, manual shots): nothing to say
	}

	Fires = 0;
	Impacts.clear();
	Hurts.clear();

	// shots the server never answered
	const double T = Now();
	while (!Waiting.empty() && T - Waiting.front().FiredAt > NotRegisteredAfter)
	{
		const Shot S = Waiting.front();
		Waiting.pop_front();
		++Misses;
		AddLine("[KING] " + PlayerName(S.Target) + ": shot not registered (the server never fired it: ping, packet loss or choke)", Orange);
	}
}

void ShotLog::Resolve(const Shot& S)
{
	char Buffer[256];
	const std::string Name = PlayerName(S.Target);
	std::string Detail = std::string(GroupName(S.HitGroup)) + ", " + std::to_string(static_cast<int>(S.Damage)) + " dmg, "
		+ std::to_string(S.HitChance) + "% hc";
	if (S.BacktrackTicks > 0) Detail += ", backtrack " + std::to_string(S.BacktrackTicks) + "t";

	// hit the target?
	for (const Hurt& H : Hurts)
	{
		if (H.Victim != S.Target) continue;

		++Hits;
		std::snprintf(Buffer, sizeof(Buffer), "[KING] hit %s in the %s for %d (%d left) | aimed: %s",
			Name.c_str(), GroupName(H.Group), H.Damage, H.Health, Detail.c_str());
		AddLine(Buffer, Green);
		return;
	}

	// hit someone else
	if (!Hurts.empty())
	{
		++Misses;
		std::snprintf(Buffer, sizeof(Buffer), "[KING] missed %s, hit %s instead (%d) | aimed: %s",
			Name.c_str(), PlayerName(Hurts.front().Victim).c_str(), Hurts.front().Damage, Detail.c_str());
		AddLine(Buffer, Orange);
		return;
	}

	++Misses;

	if (CEntity* Target = GetInterfaces()->EntityList->GetClientEntity(S.Target); !Target || !Target->IsAlive())
	{
		AddLine("[KING] missed " + Name + ": target already dead | aimed: " + Detail, Grey);
		return;
	}

	const char* Reason = "spread";
	std::string Why = "inaccuracy threw the bullet off the hitboxes";

	if (!Impacts.empty())
	{
		// where the bullet ended: the impact furthest from us
		Vector End = Impacts.front();
		float EndDistance = Geometry::Length(End - S.Eye);
		for (const Vector& I : Impacts)
		{
			const float D = Geometry::Length(I - S.Eye);
			if (D > EndDistance) { End = I; EndDistance = D; }
		}

		const Vector Dir = Geometry::Normalized(End - S.Eye);

		// does the bullet's line go through the hitboxes we aimed at?
		float Nearest = -1.f;
		for (int C = 0; C < S.CapsuleCount; ++C)
		{
			const float T = Geometry::RayCapsule(S.Eye, Dir, 8192.f, S.Capsules[C].A, S.Capsules[C].B, S.Capsules[C].Radius);
			if (T >= 0.f && (Nearest < 0.f || T < Nearest)) Nearest = T;
		}

		if (Nearest >= 0.f)
		{
			if (EndDistance + 2.f >= Nearest)
			{
				Reason = "resolver";
				Why = "the bullet went through the hitboxes and did nothing: they weren't really there (desync / fake angles";
				Why += S.BacktrackTicks > 0 ? ", or the backtrack record was off)" : ")";
			}
			else
			{
				Reason = "wall";
				Why = "the bullet stopped in a wall " + std::to_string(static_cast<int>(Nearest - EndDistance)) + " units short (autowall misjudged it)";
			}
		}
	}

	std::snprintf(Buffer, sizeof(Buffer), "[KING] missed %s: %s - %s | aimed: %s",
		Name.c_str(), Reason, Why.c_str(), Detail.c_str());
	AddLine(Buffer, Red);
}

void ShotLog::AddLine(const std::string& Text, std::uint32_t Colour)
{
	const std::string Full = Text + " [" + std::to_string(Hits) + " hit / " + std::to_string(Misses) + " miss]";

	// the game's console (~), in the line's colour. "%s" so a % in a player name can't break it.
	if (ICvar* Cvar = GetInterfaces()->ConVar)
	{
		Color C{ static_cast<std::uint8_t>(Colour >> IM_COL32_R_SHIFT), static_cast<std::uint8_t>(Colour >> IM_COL32_G_SHIFT),
			static_cast<std::uint8_t>(Colour >> IM_COL32_B_SHIFT), 255 };
		Cvar->ConsoleColorPrintf(C, "%s\n", Full.c_str());
	}

	std::lock_guard Lock(LinesLock);
	Lines.push_back({ Text, Now(), Colour });
	while (Lines.size() > MaxLines) Lines.pop_front();
}

void ShotLog::Draw()
{
	if (!GetConfig()->Aim.Rage.ShotLog) return;

	std::lock_guard Lock(LinesLock);

	const double T = Now();
	while (!Lines.empty() && T - Lines.front().Time > LineLife) Lines.pop_front();
	if (Lines.empty()) return;

	ImDrawList* Draw = ImGui::GetForegroundDrawList();
	const float Height = ImGui::GetTextLineHeight() + 2.f;
	float Y = 8.f;

	for (const Line& L : Lines)
	{
		// fade out over the last second
		const float Left = static_cast<float>(LineLife - (T - L.Time));
		const float Alpha = std::clamp(Left, 0.f, 1.f);

		const ImU32 Shadow = IM_COL32(0, 0, 0, static_cast<int>(200 * Alpha));
		const ImU32 Colour = (L.Colour & 0x00FFFFFF) | (static_cast<ImU32>(255 * Alpha) << IM_COL32_A_SHIFT);

		Draw->AddText(ImVec2(9.f, Y + 1.f), Shadow, L.Text.c_str());
		Draw->AddText(ImVec2(8.f, Y), Colour, L.Text.c_str());
		Y += Height;
	}
}

void ShotLog::Clear()
{
	HasPending = false;
	Waiting.clear();
	Fires = 0;
	Impacts.clear();
	Hurts.clear();
}
