#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/Vector.h>

class IMaterial;
struct matrix3x4_t;

// public/engine/ivmodelrender.h
struct ModelRenderInfo_t
{
	Vector Origin;
	Vector Angles;
	float Scale;
	void* Renderable;
	const void* Model;
	const matrix3x4_t* ModelToWorld;
	const matrix3x4_t* LightingOffset;
	const Vector* LightingOrigin;
	int Flags;
	int EntityIndex;
	int Skin;
	int Body;
	int HitboxSet;
	unsigned short Instance;
};

enum OverrideType_t : int
{
	OVERRIDE_NORMAL = 0,
};

class IVModelRender
{
public:
	// nullptr = back to the model's own materials
	void ForcedMaterialOverride(IMaterial* Material, OverrideType_t Type = OVERRIDE_NORMAL, int MaterialIndex = -1) noexcept
	{
		GetMemory()->Call<void>(this, 1, Material, Type, MaterialIndex);
	}

	// true while the glow pass (and anything else) has its own override on
	bool IsForcedMaterialOverride() noexcept
	{
		return GetMemory()->Call<bool>(this, 2);
	}
};
