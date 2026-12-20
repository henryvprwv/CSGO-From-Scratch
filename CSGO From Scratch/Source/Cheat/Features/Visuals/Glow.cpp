#include "Glow.h"

#include <cstdint>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Classes/CEntity.h>

namespace
{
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
