#include "WorldVisuals.h"

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Interfaces/IMaterialSystem.h>

#include <algorithm>
#include <cstring>

WorldVisuals* GetWorldVisuals()
{
	static WorldVisuals GWorldVisuals{};
	return &GWorldVisuals;
}

namespace
{
	enum class Group { None, World, Prop, Sky };

	Group Classify(const char* Name)
	{
		if (!Name) return Group::None;
		if (std::strcmp(Name, "World textures") == 0) return Group::World;
		if (std::strcmp(Name, "StaticProp textures") == 0) return Group::Prop;
		if (std::strcmp(Name, "SkyBox textures") == 0) return Group::Sky;
		return Group::None;
	}

	struct Params
	{
		float World[3] = { 1.f, 1.f, 1.f };
		float Prop[3] = { 1.f, 1.f, 1.f };
		float Sky[3] = { 1.f, 1.f, 1.f };
		float PropAlpha = 1.f;
		float WallAlpha = 1.f;
	};

	Params Build(const decltype(Config::World)& W)
	{
		Params P;

		// night: everything gets multiplied by how much light is left
		const float Light = W.Night ? 1.f - std::clamp(W.NightAmount, 0.f, 1.f) * 0.95f : 1.f;

		for (int I = 0; I < 3; ++I)
		{
			P.World[I] = Light * (W.Tint ? W.TintColor[I] : 1.f);
			P.Prop[I] = W.Props ? Light : 1.f;
			P.Sky[I] = W.Sky ? W.SkyColor[I] : Light;
		}

		P.PropAlpha = std::clamp(W.PropAlpha, 0.05f, 1.f);
		P.WallAlpha = std::clamp(W.WallAlpha, 0.05f, 1.f);
		return P;
	}

	unsigned int Hash(const Params& P)
	{
		// the floats are what we apply; compare them bit for bit
		const float* Data = reinterpret_cast<const float*>(&P);
		unsigned int H = 2166136261u;
		for (size_t I = 0; I < sizeof(Params) / sizeof(float); ++I)
		{
			unsigned int Bits;
			std::memcpy(&Bits, &Data[I], sizeof(Bits));
			H = (H ^ Bits) * 16777619u;
		}
		return H | 1u;   // never 0, that means "nothing applied"
	}
}

void WorldVisuals::Restore()
{
	for (const Touched& T : Modified)
	{
		T.Material->ColorModulate(1.f, 1.f, 1.f);
		T.Material->AlphaModulate(1.f);
		if (T.SetTranslucent) T.Material->SetMaterialVarFlag(MATERIAL_VAR_TRANSLUCENT, false);
	}

	Modified.clear();
	LastSignature = 0;
}

void WorldVisuals::Apply(bool Active)
{
	Restore();
	if (!Active) return;

	auto* System = GetInterfaces()->MaterialSystem;
	const Params P = Build(GetConfig()->World);

	for (auto Handle = System->FirstMaterial(); Handle != System->InvalidMaterial(); Handle = System->NextMaterial(Handle))
	{
		IMaterial* Material = System->GetMaterial(Handle);
		if (!Material || Material->IsErrorMaterial()) continue;

		const Group G = Classify(Material->GetTextureGroupName());
		if (G == Group::None) continue;

		const float* Color = G == Group::World ? P.World : G == Group::Prop ? P.Prop : P.Sky;
		const float Alpha = G == Group::World ? P.WallAlpha : G == Group::Prop ? P.PropAlpha : 1.f;

		Touched T;
		T.Material = Material;

		Material->ColorModulate(Color[0], Color[1], Color[2]);
		if (Alpha < 1.f)
		{
			if (!Material->GetMaterialVarFlag(MATERIAL_VAR_TRANSLUCENT))
			{
				Material->SetMaterialVarFlag(MATERIAL_VAR_TRANSLUCENT, true);
				T.SetTranslucent = true;
			}
			Material->AlphaModulate(Alpha);
		}

		Modified.push_back(T);
	}
}

void WorldVisuals::Shutdown()
{
	if (GetInterfaces()->Engine->IsInGame()) Restore();
	Modified.clear();
	LastSignature = 0;
}

void WorldVisuals::OnRenderStart()
{
	auto* I = GetInterfaces();
	const auto& W = GetConfig()->World;

	const bool InGame = I->Engine->IsInGame();
	if (!InGame)
	{
		// the map is gone and its materials with it: forget them, don't touch them
		Modified.clear();
		LastSignature = 0;
		LastCount = -1;
		WasInGame = false;
		return;
	}

	if (!Keybinds::IsOn(W))
	{
		if (!Modified.empty()) Restore();
		WasInGame = true;
		return;
	}

	// a new map loads new materials: reapply
	const int Count = I->MaterialSystem->GetNumMaterials();
	const unsigned int Signature = Hash(Build(W));

	if (Signature != LastSignature || Count != LastCount || !WasInGame)
	{
		Apply(true);
		LastSignature = Signature;
		LastCount = Count;
	}

	WasInGame = true;
}
