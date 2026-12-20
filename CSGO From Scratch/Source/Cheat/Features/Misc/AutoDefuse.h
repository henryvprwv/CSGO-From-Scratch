#pragma once

class CUserCmd;
class CEntity;

// Defuses the planted bomb for you (CT). The server starts and keeps a defuse when
// (CCSPlayer::GetUseConfigurationForHighPriorityUseEntity / UseByPlayerNow):
//   - IN_USE is held, the player is on the ground
//   - the 2D distance from the eye to the bomb (+3 up) is at most 62 (and it is in sight past 36)
//   - the command's view angles point within ~45 degrees of it to start (dot 0.7), ~60 to keep going (0.5)
// The angles only go in the command, so the screen doesn't move.
class AutoDefuse
{
public:
	void OnCreateMove(CUserCmd* Cmd);   // after the aimbots, before anti-aim (which leaves IN_USE alone)
};

AutoDefuse* GetAutoDefuse();
