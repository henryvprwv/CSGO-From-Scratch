#pragma once

class CUserCmd;
class CEntity;

// Holds commands back in CL_Move (bSendPacket = false) for a few ticks and then sends them
// together. The hook in CreateMove passes in the engine's bSendPacket flag.
class FakeLag
{
public:
	// Called once per command. Returns the new bSendPacket value: false = choke this tick.
	// OriginalSend is the engine's bSendPacket before fake lag touches it (CL_Move keeps it
	// in BL), so inactive/choked-off ticks can leave the engine's normal send logic intact.
	bool OnCreateMove(CUserCmd* Cmd, bool OriginalSend);

	// Commands held back right now, whoever held them (fake lag, fake duck or the engine itself):
	// like CClientState::chokedcommands. The CreateMove hook reports every final send decision.
	void TrackSend(bool Sent) { ChokedCommands = Sent ? 0 : ChokedCommands + 1; }
	int GetChokedCommands() const { return ChokedCommands; }

private:
	bool ShouldTrigger(CEntity* Local) const;
	static float HorizontalSpeed(CEntity* Local);
	int PickLimit(CEntity* Local);

	// Things the server has to confirm quickly. When one of them happens the commands are sent
	// without delay for a short while, so the client's prediction of it isn't corrected 0.1 s later
	// (the viewmodel animation restarting, the player snapping back when landing).
	bool ActionHappened(CUserCmd* Cmd, CEntity* Local);

	int Choked = 0;
	int ChokedCommands = 0;
	int Limit = 0;
	int Quiet = 0;                  // commands left to send straight away
	CEntity* LastWeapon = nullptr;
	int LastButtons = 0;
	bool LastOnGround = true;
	float LastReadyAt = 0.f;
	int LastClip = 0;
	unsigned int RandomState = 0x5EEDu;
};

FakeLag* GetFakeLag();
