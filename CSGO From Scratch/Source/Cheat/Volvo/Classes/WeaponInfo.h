#pragma once

#include <cstddef>

// CCSWeaponInfo as the live client lays it out (C_WeaponCSBase::GetCSWpnData).
// Only the fields the ragebot reads; everything else is padding.
// The 2019 source builds this from item schema attributes, so these offsets come from the
// shipped client, not from cs_weapon_parse.h.
struct CCSWeaponInfo
{
	char Pad0[0xC8];
	int Type;                   // 0xC8 CSWeaponType (used to check the vfunc index at runtime)
	char Pad1[0xF0 - 0xCC];
	int Damage;                 // 0xF0
	float HeadshotMultiplier;   // 0xF4
	float ArmorRatio;           // 0xF8
	int Bullets;                // 0xFC
	float Penetration;          // 0x100
	char Pad2[0x10C - 0x104];
	float Range;                // 0x10C
	float RangeModifier;        // 0x110
};

static_assert(offsetof(CCSWeaponInfo, Type) == 0xC8);
static_assert(offsetof(CCSWeaponInfo, Damage) == 0xF0);
static_assert(offsetof(CCSWeaponInfo, Penetration) == 0x100);
static_assert(offsetof(CCSWeaponInfo, Range) == 0x10C);
static_assert(offsetof(CCSWeaponInfo, RangeModifier) == 0x110);

// public/vphysics_interface.h surfacedata_t: only surfacegameprops_t matters here
struct SurfaceData
{
	char Pad0[0x50];               // physics, audio and sound name blocks
	float MaxSpeedFactor;          // 0x50
	float JumpFactor;              // 0x54
	float PenetrationModifier;     // 0x58
	float DamageModifier;          // 0x5C
	unsigned short Material;       // 0x60 CHAR_TEX_*
	bool Climbable;
};

static_assert(offsetof(SurfaceData, PenetrationModifier) == 0x58);
static_assert(offsetof(SurfaceData, Material) == 0x60);

// game/shared/decals.h
enum CharTex : unsigned short
{
	CHAR_TEX_CONCRETE = 'C',
	CHAR_TEX_METAL = 'M',
	CHAR_TEX_GRATE = 'G',
	CHAR_TEX_WOOD = 'W',
	CHAR_TEX_GLASS = 'Y',
	CHAR_TEX_FLESH = 'F',
	CHAR_TEX_PLASTIC = 'L',
	CHAR_TEX_CARDBOARD = 'U',
};

// "VPhysicsSurfaceProps001" in vphysics.dll
class IPhysicsSurfaceProps
{
public:
	const SurfaceData* GetSurfaceData(int SurfaceDataIndex) noexcept;
};
