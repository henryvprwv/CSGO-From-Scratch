#include "Glow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Classes/CEntity.h>

namespace
{
	constexpr int OutlineStyle = 0;
	constexpr float HealthFadeDuration = 2.5f;

	// GlowObjectDefinition_t as laid out in the live game. The 2019 source has m_nNextFreeSlot last;
	// later builds moved it to the front.
	struct GlowObject
	{
		int NextFreeSlot;
		CEntity* Entity;
		float R, G, B;
		float Alpha;
		bool AlphaCappedByRenderAlpha;
		float AlphaFunctionOfMaxVelocity;
		float AlphaMax;
		float PulseOverdrive;
		bool RenderWhenOccluded;
		bool RenderWhenUnoccluded;
		bool FullBloomRender;
		int FullBloomStencilTestValue;
		int RenderStyle;
		int SplitScreenSlot;

		static constexpr int EntryInUse = -2;
	};
	static_assert(sizeof(GlowObject) == 0x38);

	// CGlowObjectManager: CUtlVector<GlowObjectDefinition_t> m_GlowObjectDefinitions is first
	struct GlowManager
	{
		GlowObject* Objects;   // CUtlMemory::m_pMemory
		int AllocationCount;
		int GrowSize;
		int Count;             // CUtlVector::m_Size
		GlowObject* Elements;
		int FirstFreeSlot;
	};
}

Glow* GetGlow()
{
	static Glow GGlow{};
	return &GGlow;
}

void Glow::OnGameEvent(const IGameEvent& Event)
{
	const std::string_view Name = Event.GetName();
	if (Name == "round_start")
	{
		DamageFlashes.clear();
		return;
	}
	if (Name != "player_hurt" && Name != "player_death") return;

	const int UserId = Event.GetInt("userid");
	if (UserId <= 0) return;
	const auto I = GetInterfaces();
	const int Index = I->Engine->GetPlayerForUserID(UserId);
	if (Index < 1 || Index > I->GlobalVars->MaxClients || Index == I->Engine->GetLocalPlayer()) return;

	if (Name == "player_death")
		DamageFlashes.erase(Index);
	else if (Event.GetInt("dmg_health") > 0 && Event.GetInt("health") > 0)
		DamageFlashes.insert_or_assign(Index, DamageFlash{ UserId, I->GlobalVars->CurrentTime });
}

float Glow::DamageFlashAlpha(const ModelRenderInfo_t& Info) const
{
	const auto Flash = DamageFlashes.find(Info.EntityIndex);
	if (Flash == DamageFlashes.end()) return 0.f;

	const auto& Settings = GetConfig()->Glow;
	if (Settings.Style != OutlineStyle || !Keybinds::IsOn(Settings)) return 0.f;

	const auto I = GetInterfaces();
	const float Time = I->GlobalVars->CurrentTime;
	const float Age = Time - Flash->second.Time;
	if (Age < 0.f || Age >= HealthFadeDuration || !I->Engine->IsInGame()) return 0.f;
	if (I->Engine->GetPlayerForUserID(Flash->second.UserId) != Info.EntityIndex) return 0.f;

	const auto Local = CEntity::GetLocalPlayer();
	const auto Entity = I->EntityList->GetClientEntity(Info.EntityIndex);
	if (!Local || !Entity || Entity == Local || Entity->IsDormant() || !Entity->IsAlive()) return 0.f;
	if (Info.Model != Entity->GetModel() || (Entity->GetTeam() == Local->GetTeam() && !Settings.Teammates))
		return 0.f;

	const float Health = std::clamp(Entity->GetHealth(), 0, 100) / 100.f;
	const float Pulse = 0.4f * (std::sin(std::lerp(30.f, 10.f, Health) * Time) + 1.4f);
	return (1.f - Age / HealthFadeDuration) * Pulse;
}

void Glow::OnPostScreenEffects()
{
	const auto& Settings = GetConfig()->Glow;
	if (!Keybinds::IsOn(Settings)) return;

	auto I = GetInterfaces();
	if (!I->Engine->IsInGame()) return;

	if (!Searched)
	{
		Searched = true;
		// movups [GlowObjectManager], xmm0 ... or eax, 1
		if (auto Address = GetMemory()->FindPattern("client.dll", "0F 11 05 ? ? ? ? 83 C8 01"))
			Manager = *reinterpret_cast<void**>(Address + 3);

		std::cout << "[Glow] GlowObjectManager " << (Manager ? "Success" : "Failed") << "\n";
	}

	if (!Manager) return;

	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	auto Objects = static_cast<GlowManager*>(Manager);
	const int LocalTeam = pLocal->GetTeam();

	for (int Index = 0; Index < Objects->Count; ++Index)
	{
		GlowObject& Object = Objects->Objects[Index];
		if (Object.NextFreeSlot != GlowObject::EntryInUse || !Object.Entity) continue;

		CEntity* Entity = Object.Entity;
		const int EntIndex = Entity->GetIndex();
		if (EntIndex < 1 || EntIndex > I->GlobalVars->MaxClients) continue;
		if (Entity == pLocal || Entity->IsDormant() || !Entity->IsAlive()) continue;

		const bool Teammate = Entity->GetTeam() == LocalTeam;
		if (Teammate && !Settings.Teammates) continue;

		const float* Color = Teammate ? Settings.TeamColor : Settings.Color;

		Object.R = Color[0];
		Object.G = Color[1];
		Object.B = Color[2];
		Object.Alpha = Color[3];
		Object.AlphaMax = 1.f;
		Object.RenderStyle = Settings.Style;
		Object.RenderWhenOccluded = true;
		Object.RenderWhenUnoccluded = !Settings.OnlyBehindWalls;
		Object.FullBloomRender = false;
	}
}
