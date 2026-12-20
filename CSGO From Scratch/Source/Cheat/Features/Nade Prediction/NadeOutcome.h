#pragma once

#include <Volvo/Classes/Vector.h>

class CEntity;

// What a nade does to enemies where it goes off. Ported from the server code in cstrike15_src.
// Enemies are taken where they are now, not where they will be when the nade goes off.
namespace NadeOutcome
{
	// HE (CCSGameRules::RadiusDamage + CCSPlayer::OnTakeDamage armour):
	// most health one enemy loses, and whether that kills them
	float MaxHEDamage(CEntity* pLocal, const Vector& NadePos, bool& Kills);

	// Flash (RadiusFlash + PercentageOfFlashForPlayer): longest m_flFlashDuration given to an enemy
	float MaxFlashDuration(CEntity* pLocal, const Vector& NadePos);

	// distance from NadePos to the nearest enemy's body box, or a huge number if there is none
	float ClosestEnemy(CEntity* pLocal, const Vector& NadePos);

	// Smoke (CInferno::ExtinguishFlamesAroundSmokeGrenade): puts out at least one burning fire
	bool ExtinguishesFire(const Vector& SmokePos);
}
