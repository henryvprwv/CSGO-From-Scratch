#pragma once

#include <array>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <Volvo/Classes/Vector.h>
#include <Features/Aim/Backtrack.h>

class IGameEvent;

// Says why every ragebot shot hit or missed.
//
// The ragebot hands over what it aimed at (Prepare), and once the command is final (after fake duck
// may have held the shot back) Commit keeps it if IN_ATTACK really went out. The server's answer comes
// as game events, all in the packet of the tick that ran the shot:
//   weapon_fire (us)       the server fired: the oldest shot waiting is the one
//   bullet_impact (us)     every surface the bullet touched, the last one is where it ended
//   player_hurt (by us)    who got hit, where, for how much
// The next frame the shot gets its verdict:
//   hit         player_hurt on the target
//   resolver    the bullet went through where the target's hitboxes were when we aimed and did
//               nothing: they weren't really there (desync / fake angles, or a wrong record)
//   wall        the bullet's line would reach the hitboxes, but it stopped in a wall first (the
//               autowall thought it would get through)
//   spread      the bullet's line misses the hitboxes: inaccuracy threw it off
//   not registered: no weapon_fire within a second (ping included): the server never fired it
class ShotLog
{
public:
	// ragebot, at the end of a command that aims and attacks
	void Prepare(int Target, const Vector& Eye, const Vector& AimPoint, int HitGroup, float Damage,
		int HitChance, int BacktrackTicks, const Backtrack::Record& Record);

	// after everything that can still take IN_ATTACK away
	void Commit(bool Attacked);

	void OnEvent(IGameEvent* Event);

	// once a frame on the main thread (PaintTraverse): matches events to shots, gives verdicts
	void Update();

	// once a frame in Present: the last lines, top left
	void Draw();

	void Clear();

	// "Console: only KING": con_filter_enable 1 + con_filter_text [KING] while on, the old values back
	// when off or on unload
	void UpdateConsoleFilter();
	void RestoreConsoleFilter();

private:
	struct Capsule { Vector A, B; float Radius; int Group; };

	struct Shot
	{
		int Target = 0;
		Vector Eye, AimPoint;
		int HitGroup = 0;
		float Damage = 0.f;
		int HitChance = 0;
		int BacktrackTicks = 0;
		std::array<Capsule, 32> Capsules{};
		int CapsuleCount = 0;
		double FiredAt = 0.0;   // real time the command was made
	};

	struct Hurt { int Victim; int Group; int Damage; int Health; };

	struct Line { std::string Text; double Time; std::uint32_t Colour; };

	void Resolve(const Shot& S);
	void AddLine(const std::string& Text, std::uint32_t Colour);

	bool HasPending = false;
	Shot Pending;
	std::deque<Shot> Waiting;     // fired by us, no weapon_fire yet

	// events of the frame being collected
	int Fires = 0;
	std::vector<Vector> Impacts;
	std::vector<Hurt> Hurts;

	int Hits = 0, Misses = 0;

	bool FilterOn = false;
	std::string OldFilterEnable, OldFilterText;

	std::mutex LinesLock;         // Draw runs on the render thread
	std::deque<Line> Lines;
};

ShotLog* GetShotLog();
