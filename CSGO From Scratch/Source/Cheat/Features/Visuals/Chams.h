#pragma once

#include <optional>

#include <Volvo/Interfaces/IVModelRender.h>
#include <Volvo/Classes/Matrix3x4.h>

class IMaterial;

// names shown in the menu, same order as the material paths in Chams.cpp
inline constexpr const char* ChamsMaterialNames[] = {
	"Flat",
	"Lit",
	"Glass",
	"Crystal",
	"Gloss",
	"Glow outline",
	"Animated",
};
inline constexpr int ChamsMaterialCount = sizeof(ChamsMaterialNames) / sizeof(ChamsMaterialNames[0]);

using DrawModelExecuteFn = void(__thiscall*)(IVModelRender*, void*, const void*, const ModelRenderInfo_t&, matrix3x4_t*);

// Redraws player models with forced materials from IVModelRender::DrawModelExecute
class Chams
{
public:
	void OnRenderStart();
	void RestoreOcclusion();

	// true if it drew the model itself (then the hook must not call the original again)
	bool OnDrawModelExecute(IVModelRender* ModelRender, DrawModelExecuteFn Original,
		void* Context, const void* State, const ModelRenderInfo_t& Info, matrix3x4_t* Bones);

private:
	IMaterial* GetMaterial(int Index);

	std::optional<float> SavedOcclusion;
	IMaterial* Materials[ChamsMaterialCount] = {};
	bool Loaded[ChamsMaterialCount] = {};
};

Chams* GetChams();
