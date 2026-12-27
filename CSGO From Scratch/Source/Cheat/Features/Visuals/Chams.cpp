#include "Chams.h"

#include <cmath>
#include <format>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Volvo/Classes/CEntity.h>

namespace
{
	// materials that ship with the game, found with IMaterialSystem::FindMaterial
	constexpr const char* MaterialPaths[ChamsMaterialCount] = {
		"debug/debugdrawflat",
		"debug/debugambientcube",
		"models/inventory_items/cologne_prediction/cologne_prediction_glass",
		"models/inventory_items/trophy_majors/crystal_clear",
		"models/inventory_items/trophy_majors/gloss",
		"models/inventory_items/dogtags/dogtags_outline",
		"models/inventory_items/music_kit/darude_01/mp3_detail",
	};

	constexpr const char* TextureGroupModel = "Model textures";
}

Chams* GetChams()
{
	static Chams GChams{};
	return &GChams;
}

void Chams::OnRenderStart()
{
	const auto I = GetInterfaces();
	const auto& Settings = GetConfig()->Chams;
	if (!I->Engine->IsInGame() || !Settings.Hidden.Enabled || !Keybinds::IsOn(Settings))
	{
		RestoreOcclusion();
		return;
	}
	if (SavedOcclusion) return;

	const auto Occlusion = I->ReadCvarFloat("r_occlusion");
	if (!Occlusion || !std::isfinite(*Occlusion)) return;
	SavedOcclusion = *Occlusion;
	if (*Occlusion != 0.f) I->Engine->ClientCmdUnrestricted("r_occlusion 0");
}

void Chams::RestoreOcclusion()
{
	if (!SavedOcclusion) return;
	if (*SavedOcclusion != 0.f)
	{
		const auto Command = std::format("r_occlusion {}", *SavedOcclusion);
		GetInterfaces()->Engine->ClientCmdUnrestricted(Command.c_str());
	}
	SavedOcclusion.reset();
}

IMaterial* Chams::GetMaterial(int Index)
{
	if (Index < 0 || Index >= ChamsMaterialCount) return nullptr;

	if (!Loaded[Index])
	{
		Loaded[Index] = true;

		auto Material = GetInterfaces()->MaterialSystem->FindMaterial(MaterialPaths[Index], TextureGroupModel);
		if (Material && !Material->IsErrorMaterial())
		{
			Material->IncrementReferenceCount(); // keep it loaded across map changes
			Materials[Index] = Material;
		}
		else
		{
			std::cout << "[Chams] material not found: " << MaterialPaths[Index] << "\n";
		}
	}

	return Materials[Index];
}

bool Chams::OnDrawModelExecute(IVModelRender* ModelRender, DrawModelExecuteFn Original,
	void* Context, const void* State, const ModelRenderInfo_t& Info, matrix3x4_t* Bones)
{
	const auto& Settings = GetConfig()->Chams;
	if (!Keybinds::IsOn(Settings)) return false;

	// the glow pass draws models with its own override: leave it alone
	if (ModelRender->IsForcedMaterialOverride()) return false;

	auto I = GetInterfaces();
	if (Info.EntityIndex < 1 || Info.EntityIndex > I->GlobalVars->MaxClients) return false;

	auto pLocal = CEntity::GetLocalPlayer();
	auto Entity = I->EntityList->GetClientEntity(Info.EntityIndex);
	if (!pLocal || !Entity || Entity == pLocal || Entity->IsDormant() || !Entity->IsAlive()) return false;

	if (Entity->GetTeam() == pLocal->GetTeam() && !Settings.Teammates) return false;

	auto Draw = [&](const Config::ChamsLayer& Layer, bool ThroughWalls)
	{
		IMaterial* Material = GetMaterial(Layer.Material);
		if (!Material) return false;

		Material->SetMaterialVarFlag(MATERIAL_VAR_IGNOREZ, ThroughWalls);
		Material->SetMaterialVarFlag(MATERIAL_VAR_WIREFRAME, Layer.Wireframe);
		Material->ColorModulate(Layer.Color[0], Layer.Color[1], Layer.Color[2]);
		Material->AlphaModulate(Layer.Color[3]);

		// reflective / outline materials take their colour from $envmaptint instead
		if (auto Tint = Material->FindVar("$envmaptint"))
			Tint->SetVecValue(Layer.Color[0], Layer.Color[1], Layer.Color[2]);

		ModelRender->ForcedMaterialOverride(Material);
		Original(ModelRender, Context, State, Info, Bones);
		return true;
	};

	// 1. behind walls: drawn with depth test off, so the visible pass covers it where the player is in view
	if (Settings.Hidden.Enabled)
		Draw(Settings.Hidden, true);

	// 2. the model itself: chams material, or the normal textures
	bool DrewBase = Settings.Visible.Enabled && Draw(Settings.Visible, false);
	if (!DrewBase)
	{
		ModelRender->ForcedMaterialOverride(nullptr);
		Original(ModelRender, Context, State, Info, Bones);
	}

	// 3. overlay on top of whatever the model looks like now
	if (Settings.Overlay.Enabled)
		Draw(Settings.Overlay, false);

	ModelRender->ForcedMaterialOverride(nullptr);
	return true;
}
