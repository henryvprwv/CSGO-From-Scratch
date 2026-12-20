#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/Vector.h>

// public/studio.h (only what hitbox tests need)
struct mstudiobbox_t
{
	int Bone;
	int Group;                 // HITGROUP_*
	Vector BBMin;
	Vector BBMax;
	int NameIndex;
	Vector AngOffsetOrientation;
	float CapsuleRadius;       // > 0: capsule from BBMin to BBMax (bone space)
	int Unused[4];
};
static_assert(sizeof(mstudiobbox_t) == 0x44);

struct mstudiohitboxset_t
{
	int NameIndex;
	int NumHitboxes;
	int HitboxIndex;

	const mstudiobbox_t* Hitbox(int I) const
	{
		return reinterpret_cast<const mstudiobbox_t*>(reinterpret_cast<const char*>(this) + HitboxIndex) + I;
	}
};

struct studiohdr_t
{
	char Pad[0xAC];
	int NumHitboxSets;         // 0xAC
	int HitboxSetIndex;        // 0xB0

	const mstudiohitboxset_t* HitboxSet(int I) const
	{
		if (I < 0 || I >= NumHitboxSets) return nullptr;
		return reinterpret_cast<const mstudiohitboxset_t*>(reinterpret_cast<const char*>(this) + HitboxSetIndex) + I;
	}
};

class IVModelInfo
{
public:
	// ivmodelinfo.h order: destructor, GetModel, GetModelIndex, GetModelName
	const char* GetModelName(const void* Model) noexcept
	{
		return GetMemory()->Call<const char*>(this, 3, Model);
	}

	int GetModelIndex(const char* Name) noexcept
	{
		return GetMemory()->Call<int>(this, 2, Name);
	}

	// 30 counted in ivmodelinfo.h; 32 in the live game
	const studiohdr_t* GetStudioModel(const void* Model) noexcept
	{
		return GetMemory()->Call<const studiohdr_t*>(this, 32, Model);
	}
};
