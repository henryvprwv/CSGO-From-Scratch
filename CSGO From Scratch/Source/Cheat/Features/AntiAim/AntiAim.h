#pragma once

#include <Volvo/Classes/Vector.h>

class CUserCmd;
class CEntity;

inline constexpr int MaxJitterInterval = 32;

// Changes the angles the server gets (pitch / yaw) so your head is somewhere else than where you
// look. Runs last in CreateMove: on any command where the angles matter (shooting, knifing, using,
// throwing a nade, ladders) it leaves them alone.
//
// The angles here are the ones on every command. A separate fake angle on choked ticks
// (desync) can be layered on top of this now that fakelag can control bSendPacket.
class AntiAim
{
public:
	void OnCreateMove(CUserCmd* Cmd);

	// manual direction picked with the arrow keys: 0 none, 1 left, 2 right, 3 back
	int GetManualSide() const { return ManualSide; }

	// the final angles of the last command (what the server has), for drawing your own model.
	// False while anti-aim is off, so the model is left to the game.
	void StoreSentAngles(const Vector& Angles) { SentAngles = Angles; HasSentAngles = true; }
	void ClearSentAngles() { HasSentAngles = false; }
	bool GetSentAngles(Vector& Out) const;

private:
	bool ShouldRun(CUserCmd* Cmd, CEntity* Local) const;
	void UpdateManualKeys();
	float BaseYaw(CUserCmd* Cmd, CEntity* Local) const;
	float Pitch(CUserCmd* Cmd) const;
	float Yaw(CUserCmd* Cmd, float Base);

	int ManualSide = 0;
	bool KeyWasDown[3] = {};
	float SpinYaw = 0.f;

	Vector SentAngles{ 0.f, 0.f, 0.f };
	bool HasSentAngles = false;
};

AntiAim* GetAntiAim();
