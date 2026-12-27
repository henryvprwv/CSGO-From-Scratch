#pragma once

#include <array>
#include <deque>

#include <Volvo/Classes/Vector.h>
#include <Volvo/Classes/Matrix3x4.h>

class CUserCmd;
class CEntity;

// Lag compensation (game/server/player_lagcompensation.cpp):
// the server rewinds every player to TICKS_TO_TIME(cmd->tick_count) - lerp before testing a shot,
// as long as that time is within 0.2s of what it expects from your latency + lerp.
// Setting tick_count to an older update's simulation time makes the shot hit where the enemy was then.
class Backtrack
{
public:
	// every tick, before anything that shoots: stores each enemy's newest update
	void Update();

	// after everything that may set IN_ATTACK: points tick_count at the best record
	void OnCreateMove(CUserCmd* Cmd);

	void OnPaintTraverse();

	// Trigger bot: does a ray from Eye along Direction hit a hitbox of any valid record?
	// On a hit, OutTickCount is the tick_count that makes the server rewind to that record,
	// and OnCreateMove leaves tick_count alone for this command.
	bool TraceRecords(const Vector& Eye, const Vector& Direction, float Range, int& OutTickCount);

	void Clear();

	struct Record
	{
		float SimulationTime;
		Vector Origin;
		Vector Head;     // origin + view offset (the server's EyePosition)
		const void* Model;
		std::array<matrix3x4_t, 128> Bones;   // moved to the networked origin
	};

	// for the ragebot: newest first, by entity index (1..64)
	const std::deque<Record>& GetRecords(int Index) const { return Records[Index]; }

	// Shared timing for every record inspected in one pass.
	struct RecordTiming
	{
		float Interval;
		float Curtime;
		float Lerp;
		float MaxUnlag;
		float Correct;
		float HistoryLimit;

		bool IsValid(float SimulationTime) const;
		int TickCountFor(const Record& R) const;
	};
	RecordTiming GetRecordTiming(bool UseHistory) const;

	// someone else (trigger bot, ragebot) already chose tick_count for this command
	void MarkTickChosen() { TickChosen = true; }

private:
	float GetLerp() const;
	float ServerTime() const;

	std::deque<Record> Records[65];   // newest first, by entity index
	bool TickChosen = false;          // the trigger bot already set tick_count this command
};

Backtrack* GetBacktrack();
