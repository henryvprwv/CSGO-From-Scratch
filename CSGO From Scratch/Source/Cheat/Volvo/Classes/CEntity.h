#pragma once
#include <cstdint>

#include <Core/NetVars/NetVars.h>
#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/Vector.h>
#include <Volvo/Classes/Matrix3x4.h>

class CClientClass;
class CUserCmd;
struct CCSWeaponInfo;

class CEntity
{
public:
	NETVAR(GetMoveType, "C_BaseEntity->m_MoveType", int);
	NETVAR(GetFlags, "CBasePlayer->m_fFlags", int);
	NETVAR(Immune, "CCSPlayer->m_bGunGameImmunity", bool);
	NETVAR(GetVelocity, "CCSPlayer->m_vecVelocity[0]", Vector);
	NETVAR(HealthShotExpTime, "CCSPlayer->m_flHealthShotBoostExpirationTime", float);
	NETVAR(IsScoped, "CCSPlayer->m_bIsScoped", bool);
	NETVAR(ResumeZoom, "CCSPlayer->m_bResumeZoom", bool);
	NETVAR(IsDefusing, "CCSPlayer->m_bIsDefusing", bool);
	NETVAR(HasDefuser, "CCSPlayer->m_bHasDefuser", bool);
	NETVAR(IsInBuyZone, "CCSPlayer->m_bInBuyZone", bool);
	NETVAR(OwnerEntity, "CBaseEntity->m_hOwnerEntity", unsigned long);

	// planted bomb (CPlantedC4)
	NETVAR(C4Blow, "CPlantedC4->m_flC4Blow", float);                  // curtime it goes off
	NETVAR(C4TimerLength, "CPlantedC4->m_flTimerLength", float);
	NETVAR(C4DefuseLength, "CPlantedC4->m_flDefuseLength", float);    // 5 with a kit, 10 without
	NETVAR(C4DefuseCountDown, "CPlantedC4->m_flDefuseCountDown", float);
	NETVAR(C4Ticking, "CPlantedC4->m_bBombTicking", bool);
	NETVAR(C4Defused, "CPlantedC4->m_bBombDefused", bool);
	NETVAR(C4Site, "CPlantedC4->m_nBombSite", int);                   // 0 = A, 1 = B
	NETVAR(C4Defuser, "CPlantedC4->m_hBombDefuser", unsigned long);   // out of the scope after a shot; the gun zooms back in by itself
	NETVAR(ZoomLevel, "CWeaponCSBaseGun->m_zoomLevel", int);   // weapon: 0 unzoomed, 1 first zoom, 2 second

	// weapon stuff:
	NETVAR(GetClip, "CBaseCombatWeapon->m_iClip1", int);
	NETVAR(WeaponOwner, "CBaseCombatWeapon->m_hOwner", unsigned long);

	// nade stuff:
	NETVAR(IsPinPulled, "CBaseCSGrenade->m_bPinPulled", bool);
	NETVAR(GrenadeVelocity, "CBaseGrenade->m_vecVelocity", Vector);
	NETVAR(GrenadeThrower, "CBaseGrenade->m_hThrower", unsigned long);
	NETVAR(GetThrowStrength, "CBaseCSGrenade->m_flThrowStrength", float);
	NETVAR(GetThrowTime, "CBaseCSGrenade->m_fThrowTime", float); // > 0 between releasing and the nade spawning
	NETVAR(GetItemDefinitionIndex, "CBaseAttributableItem->m_iItemDefinitionIndex", short);

	// collision / misc:
	NETVAR(GetCollisionGroup, "CBaseEntity->m_CollisionGroup", int);
	NETVAR(GetEffects, "CBaseEntity->m_fEffects", int);
	NETVAR(GetViewOffset, "CCSPlayer->m_vecViewOffset[0]", Vector);
	NETVAR(IsGlassBroken, "CBreakableSurface->m_bIsBroken", bool);

	// prediction:
	NETVAR(GetTickBase, "CCSPlayer->m_nTickBase", int);
	NETVAR(GetSimulationTime, "CBaseEntity->m_flSimulationTime", float);
	NETVAR(GetNetworkOrigin, "CBaseEntity->m_vecOrigin", Vector);   // last networked origin, not interpolated

	// players (nade auto-release):
	NETVAR(GetTeam, "CBaseEntity->m_iTeamNum", int);
	NETVAR(GetArmor, "CCSPlayer->m_ArmorValue", int);
	NETVAR(GetEyeAngles, "CCSPlayer->m_angEyeAngles[0]", Vector);

	// removals
	NETVAR(FlashMaxAlpha, "CCSPlayer->m_flFlashMaxAlpha", float);
	NETVAR(ViewPunchAngle, "CCSPlayer->m_viewPunchAngle", Vector);
	NETVAR(AimPunchAngle, "CCSPlayer->m_aimPunchAngle", Vector);

	// ragebot (damage / when the gun can fire). Netvars of nested tables are keyed by their
	// table name too: m_flNextPrimaryAttack lives in DT_LocalActiveWeaponData.
	NETVAR(HasHelmet, "CCSPlayer->m_bHasHelmet", bool);
	NETVAR(HasHeavyArmor, "CCSPlayer->m_bHasHeavyArmor", bool);
	NETVAR(GetNextAttack, "CCSPlayer->m_flNextAttack", float);
	NETVAR(GetNextPrimaryAttack, "CLocalActiveWeaponData->m_flNextPrimaryAttack", float);
	NETVAR(GetNextSecondaryAttack, "CLocalActiveWeaponData->m_flNextSecondaryAttack", float);
	NETVAR(GetAccuracyPenalty, "CWeaponCSBase->m_fAccuracyPenalty", float);
	NETVAR(GetRecoilIndex, "CWeaponCSBase->m_flRecoilIndex", float);

	NETVAR(DefaultFov, "CBasePlayer->m_iDefaultFOV", int);
	NETVAR(FovTarget, "CBasePlayer->m_iFOV", int);            // zoom fov (0 = default)
	NETVAR(FovStart, "CBasePlayer->m_iFOVStart", int);        // where the zoom lerp starts

	// duck state (predicted for the local player) and the speed the current weapon allows
	NETVAR(GetDuckAmount, "CCSPlayer->m_flDuckAmount", float);
	NETVAR(GetDuckSpeed, "CCSPlayer->m_flDuckSpeed", float);
	NETVAR(GetMaxSpeed, "CCSPlayer->m_flMaxspeed", float);

	// skin changer (weapons are CBaseAttributableItem; the econ item fields are flattened into it)
	NETVAR(ItemIDHigh, "CBaseAttributableItem->m_iItemIDHigh", int);
	NETVAR(AccountID, "CBaseAttributableItem->m_iAccountID", int);
	NETVAR(EntityQuality, "CBaseAttributableItem->m_iEntityQuality", int);
	NETVAR(OriginalOwnerXuidLow, "CBaseAttributableItem->m_OriginalOwnerXuidLow", int);
	NETVAR(FallbackPaintKit, "CBaseAttributableItem->m_nFallbackPaintKit", int);
	NETVAR(FallbackSeed, "CBaseAttributableItem->m_nFallbackSeed", int);
	NETVAR(FallbackWear, "CBaseAttributableItem->m_flFallbackWear", float);
	NETVAR(FallbackStatTrak, "CBaseAttributableItem->m_nFallbackStatTrak", int);
	NETVAR(ModelIndex, "CBaseEntity->m_nModelIndex", int);
	NETVAR(WeaponWorldModel, "CBaseCombatWeapon->m_hWeaponWorldModel", unsigned long);
	NETVAR(ViewModelWeapon, "CBaseViewModel->m_hWeapon", unsigned long);
	NETVAR(ViewModelHandle, "CBasePlayer->m_hViewModel[0]", unsigned long);
	NETVAR(MyWeapons, "CBaseCombatCharacter->m_hMyWeapons", unsigned long);    // first of an array of handles
	NETVAR(MyWearables, "CBaseCombatCharacter->m_hMyWearables", unsigned long);

	// molotov / incendiary fire (CInferno). The delta arrays hold 100 ints each, relative to the
	// inferno's origin; index them with (&FireXDelta())[i].
	NETVAR(GetFireCount, "CInferno->m_fireCount", int);
	NETVAR(FireXDelta, "CInferno->m_fireXDelta", int);
	NETVAR(FireYDelta, "CInferno->m_fireYDelta", int);
	NETVAR(FireZDelta, "CInferno->m_fireZDelta", int);
	NETVAR(FireIsBurning, "CInferno->m_bFireIsBurning", bool);

	// C_BasePlayer::pl.v_angle (CPlayerState: bool deadflag, then QAngle v_angle at +4). Not networked;
	// prediction sets it from each command, and the local player's model is posed from it.
	Vector& ViewAngles() noexcept
	{
		static constexpr std::uint32_t HashVal = FNV::HashConst("CCSPlayer->deadflag");
		const auto& NetVarData = GetNetVars()->Data;
		const auto It = NetVarData.find(HashVal);

		static Vector Dummy{};
		if (It == NetVarData.end()) return Dummy;

		return *reinterpret_cast<Vector*>(reinterpret_cast<std::uintptr_t>(this) + It->second + 0x4);
	}

	// C_BasePlayer::m_pCurrentCommand sits 0xC before m_hConstraintEntity:
	// m_pCurrentCommand, m_hViewEntity, m_bShouldDrawPlayerWhileUsingViewEntity (+pad), m_hConstraintEntity
	CUserCmd*& CurrentCommand() noexcept
	{
		static constexpr std::uint32_t HashVal = FNV::HashConst("CCSPlayer->m_hConstraintEntity");
		const auto& NetVarData = GetNetVars()->Data;
		const auto It = NetVarData.find(HashVal);

		static CUserCmd* Dummy = nullptr;
		if (It == NetVarData.end()) return Dummy;

		return *reinterpret_cast<CUserCmd**>(reinterpret_cast<std::uintptr_t>(this) + It->second - 0xC);
	}

	// IClientNetworkable (this + 0x8)::GetClientClass
	CClientClass* GetClientClass() noexcept
	{
		return GetMemory()->Call<CClientClass*>(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(this) + 0x8), 2);
	}

	// IClientNetworkable (this + 0x8)::IsDormant: not updated by the server right now
	bool IsDormant() noexcept
	{
		return GetMemory()->Call<bool>(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(this) + 0x8), 9);
	}

	// IClientRenderable (this + 0x4)::GetModel
	const void* GetModel() noexcept
	{
		return GetMemory()->Call<const void*>(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(this) + 0x4), 8);
	}

	bool IsAlive()
	{
		return GetHealth() > 0;
	}

	constexpr bool SetupBones(matrix3x4_t* Out, std::int32_t Max, float CurrentTime, int Mask = 0x000FFF00) noexcept
	{
		return GetMemory()->Call<bool>(this + 0x4, 13, Out, Max, Mask, CurrentTime);
	}

	constexpr std::int32_t GetIndex() noexcept
	{
		return GetMemory()->Call<std::int32_t>(this + 0x8, 10);
	}

	const Vector& GetAbsOrigin() noexcept
	{
		return GetMemory()->Call<const Vector&>(this, 10);
	}

	std::int32_t GetHealth() noexcept
	{
		return GetMemory()->Call<std::int32_t>(this, 122);
	}

	Vector GetEyePosition() noexcept
	{
		Vector EyePosition;
		GetMemory()->Call<void>(this, 285, &EyePosition);
		return EyePosition;
	}

	 Vector GetAimPunch() noexcept
	 {
	 	Vector AimPunch;
	 	GetMemory()->Call<void>(this, 346, &AimPunch);
	 	return AimPunch;
	 }

	 float GetSpeed()
	 {
		 return sqrt(GetVelocity().LengthSqr());
	 }

	 // weapon stuff:

	 CEntity* GetActiveWeapon() noexcept
	 {
		 return GetMemory()->Call<CEntity*>(this, 268);
	 }

     int GetWeaponType() noexcept
	 {
		 return GetMemory()->Call<int>(this, 455);
	 }

	 // C_WeaponCSBase::GetSpread / GetInaccuracy (radians, as fx_cs_shared.cpp uses them)
	 float GetSpread() noexcept
	 {
		 return GetMemory()->Call<float>(this, 453);
	 }

	 float GetInaccuracy() noexcept
	 {
		 return GetMemory()->Call<float>(this, 483);
	 }

	 // C_WeaponCSBase::UpdateAccuracyPenalty, the virtual right after GetInaccuracy (weapon_csbase.h;
	 // the fishtail pair between them is compiled out). Brings m_fAccuracyPenalty up to the current
	 // movement / duck / air state, which the server does in ItemPostFrame before the shot.
	 void UpdateAccuracyPenalty() noexcept
	 {
		 GetMemory()->Call<void>(this, 484);
	 }

	 // C_WeaponCSBase::GetCSWpnData. nullptr if the vtable index can't be confirmed.
	 const CCSWeaponInfo* GetWeaponData() noexcept;

	static CEntity* GetLocalPlayer() noexcept;
};

// https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/public/const.h#L192-L211
enum MoveType_t
{
	MOVETYPE_NONE = 0,			// never moves
	MOVETYPE_ISOMETRIC,			// For players -- in TF2 commander view, etc.
	MOVETYPE_WALK,				// Player only - moving on the ground
	MOVETYPE_STEP,				// gravity, special edge handling -- monsters use this
	MOVETYPE_FLY,				// No gravity, but still collides with stuff
	MOVETYPE_FLYGRAVITY,		// flies through the air + is affected by gravity
	MOVETYPE_VPHYSICS,			// uses VPHYSICS for simulation
	MOVETYPE_PUSH,				// no clip to world, push and crush
	MOVETYPE_NOCLIP,			// No gravity, no collisions, still do velocity/avelocity
	MOVETYPE_LADDER,			// Used by players only when going onto a ladder
	MOVETYPE_OBSERVER,			// Observer movement, depends on player's observer mode
	MOVETYPE_CUSTOM,			// Allows the entity to describe its own physics

	// should always be defined as the last item in the list
	MOVETYPE_LAST = MOVETYPE_CUSTOM,

	MOVETYPE_MAX_BITS = 4
};

//https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/public/const.h
enum EFlags : std::int32_t
{
	FL_ONGROUND = (1 << 0),
	FL_DUCKING = (1 << 1),
	FL_ANIMDUCKING = (1 << 2),
	FL_WATERJUMP = (1 << 3),
	FL_ONTRAIN = (1 << 4),
	FL_INRAIN = (1 << 5),
	FL_FROZEN = (1 << 6),
	FL_ATCONTROLS = (1 << 7),
	FL_CLIENT = (1 << 8),
	FL_FAKECLIENT = (1 << 9),
	FL_INWATER = (1 << 10),
	FL_FLY = (1 << 11),
	FL_SWIM = (1 << 12),
	FL_CONVEYOR = (1 << 13),
	FL_NPC = (1 << 14),
	FL_GODMODE = (1 << 15),
	FL_NOTARGET = (1 << 16),
	FL_AIMTARGET = (1 << 17),
	FL_PARTIALGROUND = (1 << 18),
	FL_STATICPROP = (1 << 19),
	FL_GRAPHED = (1 << 20),
	FL_GRENADE = (1 << 21),
	FL_STEPMOVEMENT = (1 << 22),
	FL_DONTTOUCH = (1 << 23),
	FL_BASEVELOCITY = (1 << 24),
	FL_WORLDBRUSH = (1 << 25),
	FL_OBJECT = (1 << 26),
	FL_KILLME = (1 << 27),
	FL_ONFIRE = (1 << 28),
	FL_DISSOLVING = (1 << 29),
	FL_TRANSRAGDOLL = (1 << 30),
	FL_UNBLOCKABLE_BY_PLAYER = (1 << 31)
};

//https://github.com/RileyKun/cstrike15_src-2019/blob/a4c7aaea259319aca272839f688a3f4d9fe1cb2c/game/shared/cstrike15/cs_weapon_id.h#L28-L49
enum CSWeaponType
{
	WEAPONTYPE_KNIFE = 0,
	WEAPONTYPE_PISTOL,
	WEAPONTYPE_SUBMACHINEGUN,
	WEAPONTYPE_RIFLE,
	WEAPONTYPE_SHOTGUN,
	WEAPONTYPE_SNIPER_RIFLE,
	WEAPONTYPE_MACHINEGUN,
	WEAPONTYPE_C4,
	WEAPONTYPE_TASER,
	WEAPONTYPE_GRENADE,
	WEAPONTYPE_EQUIPMENT,
	WEAPONTYPE_STACKABLEITEM,

	WEAPONTYPE_FISTS,
	WEAPONTYPE_BREACHCHARGE,
	WEAPONTYPE_TABLET,
	WEAPONTYPE_MELEE,

	WEAPONTYPE_UNKNOWN
};

// https://github.com/RileyKun/cstrike15_src-2019/blob/a4c7aaea259319aca272839f688a3f4d9fe1cb2c/public/cdll_int.h#L134-L159

typedef struct PlayerInfoS
{
	// version for future compatibility
	std::uint64_t	version;
	// network xuid
	std::uint64_t	XUID;
	// scoreboard information
	char			Name[128];
	// local server user ID, unique while server is running
	int				UserID;
	// global unique player identifer
	char			Guid[33];
	// friends identification number
	std::uint32_t	FriendsID;
	// friends name
	char			FriendsName[128];
	// true, if player is a bot controlled by game.dll
	bool			FakePlayer;
	// true if player is the HLTV proxy
	bool			IsHLTV;
	// custom files CRC for this player
	std::uint32_t	CustomFiles[4];
	// this counter increases each time the server downloaded a new file
	unsigned char	FilesDownloaded;
} PlayerInfo;

enum HitGroup
{
	HITGROUP_GENERIC,
	HITGROUP_HEAD,
	HITGROUP_CHEST,
	HITGROUP_STOMACH,
	HITGROUP_LEFTARM,
	HITGROUP_RIGHTARM,
	HITGROUP_LEFTLEG,
	HITGROUP_RIGHTLEG,
	HITGROUP_NECK,
	HITGROUP_GEAR = 10
};
