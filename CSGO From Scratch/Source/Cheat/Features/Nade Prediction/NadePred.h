#pragma once

#include <vector>
#include <unordered_map>

#include <Volvo/Classes/CUserCmd.h>

class CEntity;

// Mirrors the server code in cstrike15_src:
//   throw:   CBaseCSGrenade::ThrowGrenade            (weapon_basecsgrenade.cpp)
//   flight:  CBaseEntity::PhysicsToss                (physics_main_shared.cpp)
//   bounce:  CBaseCSGrenadeProjectile::ResolveFlyCollisionCustom
class NadePred
{
public:
	// call between GetEnginePrediction()->Start() and End()
	void OnCreateMove(CUserCmd* Cmd);
	void OnPaintTraverse();

	// drops the aiming preview; trajectories already thrown stay until they expire
	void Clear();

private:
	enum class NadeType { None, HE, Flash, Smoke, Decoy, Molotov };

	struct Trajectory
	{
		std::vector<Vector> Points;  // position every tick
		std::vector<float>  Times;   // seconds since the throw, one per point
		std::vector<Vector> Bounces;
		std::vector<float>  BounceTimes;
		float EndTime = 0.f;         // when it detonates (or the simulation gave up)
		bool  Detonates = false;     // false if the simulation ran out of time
		float StartTime = 0.f;       // GlobalVars->RealTime when it was thrown
	};

	static NadeType GetNadeType(short ItemDefinitionIndex);

	// Flown: seconds the nade has been in the air already (a nade seen mid-flight). Thrower: who the
	// traces skip (pLocal if null)
	void Simulate(CEntity* pLocal, NadeType Type, const Vector& Src, const Vector& Velocity, Trajectory& Out,
		float Flown = 0.f, CEntity* Thrower = nullptr);
	void Draw(const Trajectory& Path, float HideBefore, const float* Color = nullptr) const;
	void DrawEnemyNades(CEntity* pLocal);

	// auto release: does the predicted detonation meet one of the enabled conditions
	bool ShouldAutoRelease(CEntity* pLocal, NadeType Type, const Trajectory& Path) const;

	Trajectory Preview;             // while aiming
	bool HasPreview = false;
	std::vector<Trajectory> Thrown; // in the air, drawn until they expire

	// m_fThrowTime of the throw we already saved, so one throw is only saved once
	float SavedThrowTime = 0.f;
	bool AutoReleased = false;   // auto release let go of the nade being thrown (straight throw applies)
	bool AutoPulled = false;     // auto release pulled the pin itself (holds it until it lets go)
	std::unordered_map<const void*, float> FirstSeen;   // enemy nade -> RealTime it was first seen
};

NadePred* GetNadePred();
