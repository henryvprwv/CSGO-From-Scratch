#pragma once

#include <Volvo/Classes/Vector.h>

class CEntity;
struct CCSWeaponInfo;

// Client-side copy of the server's bullet: CCSPlayer::FireBullet + HandleBulletPenetration
// (game/shared/cstrike15/cs_player_shared.cpp, sv_penetration_type 1) and the damage scaling in
// CCSPlayer::TraceAttack / OnTakeDamage (game/server/cstrike15/cs_player.cpp).
//
// It answers "if I shoot at Point, how much health does Target lose?". The target is not traced
// (its records may be in the past): the bullet flies straight to Point through the world, and
// HitGroup says which body part Point is on. Other players in the way are ignored.
namespace Autowall
{
	struct Result
	{
		float Damage = 0.f;      // health the target loses (0 = the bullet never gets there)
		int Penetrations = 0;    // walls the bullet went through on the way
	};

	Result Simulate(CEntity* Local, const CCSWeaponInfo* Info, int WeaponType,
		const Vector& Start, const Vector& Point, CEntity* Target, int HitGroup,
		bool AllowPenetration = true, float MinWallDamage = 1.f);

	// hit group multiplier, mp_damage_scale_*, and armor (what reaches health)
	float ScaleDamage(float Damage, int HitGroup, CEntity* Target, const CCSWeaponInfo* Info);
}
