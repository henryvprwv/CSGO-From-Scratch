#include "WorldVisuals.h"

#include <Core/Assets/GameAssets.h>
#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Interfaces/IMaterialSystem.h>

#include <algorithm>
#include <cstring>
#include <iostream>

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

	IMaterialVar* DefinedVar(IMaterial& Material, const char* Name)
	{
		auto* Var = Material.FindVar(Name);
		return Var && Var->IsDefined() ? Var : nullptr;
	}

	bool HasTexture(IMaterialVar* Var)
	{
		auto* Texture = Var ? Var->GetTextureValue() : nullptr;
		return Texture && !Texture->IsError();
	}

	bool HasSkyboxTexture(IMaterial& Material, bool UseCompressedHDR)
	{
		// Follow the sampler selection in Sky_HDR_DX9. Unlit sky materials use $basetexture.
		if (UseCompressedHDR)
			if (auto* Compressed = DefinedVar(Material, "$hdrcompressedtexture"))
				return HasTexture(Compressed);

		if (auto* First = DefinedVar(Material, "$hdrcompressedtexture0"))
			return HasTexture(First) && HasTexture(DefinedVar(Material, "$hdrcompressedtexture1")) &&
				HasTexture(DefinedVar(Material, "$hdrcompressedtexture2"));

		if (auto* HDR = DefinedVar(Material, "$hdrbasetexture")) return HasTexture(HDR);
		return HasTexture(DefinedVar(Material, "$basetexture"));
	}

	bool HasSkyboxMaterials(const std::string& Name)
	{
		if (!GameAssets::IsSkyboxName(Name)) return false;

		auto* I = GetInterfaces();
		const bool UseCompressedHDR = I->ReadCvarFloat("mat_use_compressed_hdr_textures").value_or(1.f) != 0.f;
		for (const auto Face : GameAssets::SkyboxFaces)
		{
			std::string Path = "skybox/" + Name;
			Path += Face;
			auto* Material = I->MaterialSystem->FindMaterial(Path.c_str(), "SkyBox textures", false);
			if (!Material || Material->IsErrorMaterial() || !HasSkyboxTexture(*Material, UseCompressedHDR)) return false;
		}
		return true;
	}
}

void WorldVisuals::Restore()
{
	for (const Touched& T : Modified)
	{
		T.Material->ColorModulate(T.OriginalColor[0], T.OriginalColor[1], T.OriginalColor[2]);
		if (T.ChangedAlpha) T.Material->AlphaModulate(T.OriginalAlpha);
		if (T.SetTranslucent) T.Material->SetMaterialVarFlag(MATERIAL_VAR_TRANSLUCENT, false);
	}

	Modified.clear();
	LastSignature = 0;
}

void WorldVisuals::Apply(bool PreserveSkyColor)
{
	Restore();

	auto* System = GetInterfaces()->MaterialSystem;
	const Params P = Build(GetConfig()->World);

	for (auto Handle = System->FirstMaterial(); Handle != System->InvalidMaterial(); Handle = System->NextMaterial(Handle))
	{
		IMaterial* Material = System->GetMaterial(Handle);
		if (!Material || Material->IsErrorMaterial()) continue;

		const Group G = Classify(Material->GetTextureGroupName());
		if (G == Group::None || (G == Group::Sky && PreserveSkyColor)) continue;

		const float* Color = G == Group::World ? P.World : G == Group::Prop ? P.Prop : P.Sky;
		const float Alpha = G == Group::World ? P.WallAlpha : G == Group::Prop ? P.PropAlpha : 1.f;

		Touched T;
		T.Material = Material;
		if (G == Group::Sky) Material->GetColorModulation(T.OriginalColor);

		Material->ColorModulate(Color[0], Color[1], Color[2]);
		if (Alpha < 1.f)
		{
			T.OriginalAlpha = Material->GetAlphaModulation();
			T.ChangedAlpha = true;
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
	RestoreSkybox();
	if (GetInterfaces()->Engine->IsInGame()) Restore();
	Modified.clear();
	LastSignature = 0;
}

void WorldVisuals::SetSkyboxSelection(const std::string& Name)
{
	std::lock_guard Lock(SkyboxSelectionLock);
	if (RequestedSkybox == Name) return;
	RequestedSkybox = Name;
	SkyboxUnavailable = false;
}

void WorldVisuals::RestoreSkybox()
{
	if (AppliedSkybox.empty()) return;

	auto* Sky = GetInterfaces()->ConVar->FindVar("sv_skyname");
	if (Sky && AppliedSkybox == Sky->GetString())
		Sky->SetValue(OriginalSkybox.c_str());
	AppliedSkybox.clear();
	OriginalSkybox.clear();
}

bool WorldVisuals::UpdateSkybox()
{
	std::string Selection;
	{
		std::lock_guard Lock(SkyboxSelectionLock);
		Selection = RequestedSkybox;
	}
	if (Selection != CheckedSkybox)
	{
		CheckedSkybox = Selection;
		SkyboxAvailable = HasSkyboxMaterials(Selection);
		SkyboxUnavailable = !Selection.empty() && !SkyboxAvailable;
		if (!Selection.empty() && !SkyboxAvailable)
			std::cout << "[World visuals] Skybox unavailable: " << Selection << '\n';
	}
	if (!SkyboxAvailable)
	{
		RestoreSkybox();
		return false;
	}

	// R_DrawSkyBox reloads its materials when this value changes.
	auto* Sky = GetInterfaces()->ConVar->FindVar("sv_skyname");
	if (!Sky)
	{
		SkyboxUnavailable = true;
		return false;
	}
	const std::string_view Current = Sky->GetString();
	if (Current != Selection)
	{
		if (Current != AppliedSkybox) OriginalSkybox = Current;
		Sky->SetValue(Selection.c_str());
		if (Selection != Sky->GetString())
		{
			SkyboxAvailable = false;
			SkyboxUnavailable = true;
			RestoreSkybox();
			return false;
		}
		AppliedSkybox = Selection;
	}
	SkyboxUnavailable = false;
	return true;
}

void WorldVisuals::OnRenderStart()
{
	auto* I = GetInterfaces();
	const auto& W = GetConfig()->World;

	const bool InGame = I->Engine->IsInGame();
	if (!InGame)
	{
		RestoreSkybox();
		LevelName.clear();
		CheckedSkybox.clear();
		SkyboxAvailable = false;
		SkyboxUnavailable = false;
		// the map is gone and its materials with it: forget them, don't touch them
		Modified.clear();
		LastSignature = 0;
		LastCount = -1;
		return;
	}

	const char* Name = I->Engine->GetLevelName();
	if (Name && LevelName != Name)
	{
		LevelName = Name;
		OriginalSkybox.clear();
		AppliedSkybox.clear();
		CheckedSkybox.clear();
		SkyboxAvailable = false;
		Modified.clear();
		LastSignature = 0;
		LastCount = -1;
	}
	const bool ReplacementActive = UpdateSkybox();
	const bool PreserveSkyColor = ReplacementActive && !(W.Sky && W.TintReplacementSkybox);

	if (!Keybinds::IsOn(W))
	{
		if (!Modified.empty()) Restore();
		return;
	}

	// a new map loads new materials: reapply
	const int Count = I->MaterialSystem->GetNumMaterials();
	const unsigned int Signature = Hash(Build(W));

	if (Signature != LastSignature || Count != LastCount || PreserveSkyColor != LastPreservedSkyColor)
	{
		Apply(PreserveSkyColor);
		LastSignature = Signature;
		LastCount = Count;
		LastPreservedSkyColor = PreserveSkyColor;
	}
}
