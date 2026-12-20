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
//   1. every enemy with lag compensation records (Backtrack) inside the FOV is a candidate
//   2. for the newest record (and, with backtrack on, the oldest one the server still accepts)
//      each enabled hitbox is scanned: centre first, multipoints only if the centre is no good
//   3. each point gets the damage the server would deal (Autowall), checked against min damage
//   4. the best point of the best target is checked for hit chance (spread cone vs hitboxes)
//   5. aim (silent), fire, and set tick_count so the server rewinds the target to that record
class Ragebot
{
public:
	void OnCreateMove(CUserCmd* Cmd);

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

	bool ScanRecord(const Context& Ctx, CEntity* Target, const Backtrack::Record& Record, AimPoint& Out, bool Collect) const;
	bool ScanPoint(const Context& Ctx, CEntity* Target, const Vector& Point, int HitGroup, bool IsCentre, AimPoint& Best) const;
	bool HitChance(const Context& Ctx, CEntity* Target, const Vector& AimAngles, const Backtrack::Record& Record) const;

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
