#pragma once

#include <vector>

#include <Volvo/Classes/Vector.h>
#include <Features/Aim/Backtrack.h>

class CUserCmd;
class CEntity;
struct CCSWeaponInfo;
struct mstudiobbox_t;

// HvH aimbot. Runs between EnginePrediction::Start and End, so the eye position, velocity
// (inaccuracy) and tick base are what the server will have when it runs this command.
//
// Per command:
//   1. every enemy with valid lag compensation records (Backtrack) is a candidate
//   2. for the newest record (and, with backtrack on, every valid historical record)
//      each enabled hitbox is scanned: centre first, multipoints only if the centre is no good
//   3. each point gets the damage the server would deal (Autowall), checked against min damage
//   4. records are ranked by point score, preferring newer ties; rejected hit chance tries the
//      next record / target in the requested target order (spread cone vs hitboxes)
//   5. aim (silent), fire, and set tick_count so the server rewinds the target to that record
class Ragebot
{
public:
	void OnCreateMove(CUserCmd* Cmd, const Vector& InitialVelocity, bool StartedOnGround);

	// "Show multipoints": the points the last scan looked at, drawn on the enemies
	void OnPaintTraverse();

private:
	struct AimPoint
	{
		Vector Position;
		int HitGroup = 0;
		float Damage = 0.f;
		float Score = -1.f;
	};

	struct Context
	{
		CEntity* Local;
		CEntity* Weapon;
		const CCSWeaponInfo* Info;
		int WeaponType;
		Vector Eye;
	};

	struct ScanDamageCache;
	bool ScanRecord(const Context& Ctx, CEntity* Target, const Backtrack::Record& Record, AimPoint& Out,
		ScanDamageCache& Cache, bool Collect, bool FirstValid) const;
	bool ScanPoint(const Context& Ctx, CEntity* Target, const Vector& Point, int HitGroup, bool IsCentre,
		float Health, AimPoint& Best, ScanDamageCache& Cache) const;
	bool HitChance(const Context& Ctx, CEntity* Target, const Vector& AimAngles, const Vector& AimPosition,
		const Backtrack::Record& Record, float Inaccuracy, float Spread) const;

	mutable std::vector<Vector> Points;   // scratch, reused every scan

	// for drawing: every point of the newest record of each scanned enemy, and the one aimed at
	struct DrawPoint { Vector Position; bool Centre; };
	mutable std::vector<DrawPoint> DrawPoints;
	Vector DrawAim;
	bool HasDrawAim = false;
	bool DrawAimAhead = false;   // the aim point comes from the scope-ahead scan
	double DrawTime = 0.0;
};

Ragebot* GetRagebot();
