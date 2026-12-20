#pragma once

#include <Volvo/Classes/Vector.h>

class CUserCmd;
class CViewSetup;

// Fake duck, synced to the choke batches: 14 commands are held back and the 15th is sent with them.
// The server runs a whole batch when the packet arrives and other players only get the state at the
// end of it, so the batch can do anything in between as long as it ends crouched.
//
// Each batch: stand up (release duck) until the duck amount reaches 0, which is the one command per
// batch that fires (from standing eye height), then hold duck for the rest so the batch ends crouched.
// Rates from CCSGameMovement::Duck (cs_gamemovement.cpp), duck speed 8 (CS_PLAYER_DUCK_SPEED_IDEAL):
//   unduck: amount -= max(1.5, duck speed) * tick        (0.125 per command at 64 tick)
//   duck:   amount += duck speed * 0.8 * tick           (0.1 per command at 64 tick)
// At 64 tick that settles into: 7 commands up (the 7th fires), 8 down, sent at 0.8 crouched, every batch.
// At 128 tick a batch is only 0.12 s and others see you about half crouched.
//
// The duck is never allowed to finish (amount 1): FinishDuck stamps m_flLastDuckTime and the next duck
// press inside sv_timebetweenducks would be ignored. IN_BULLRUSH is kept set too: without it every
// press / release of duck costs duck speed (CCSGameMovement::CheckParameters).
class FakeDuck
{
public:
	// before engine prediction, so the predicted eye height matches what the server will do
	void OnCreateMove(CUserCmd* Cmd);

	// after the aimbots: with "shoot at the top" on, holds IN_ATTACK back until the standing command
	void FilterAttack(CUserCmd* Cmd);

	// the bSendPacket value to use while IsActive()
	bool ShouldSend() const;

	// the final send decision for this command (CreateMove hook), active or not
	void OnSendDecided(bool Sent);

	// the duck amount the server shows others (the last sent command), for drawing the local model
	bool GetSentAmount(float& Out) const;

	bool IsActive() const { return Active; }

	// The ragebot's shoot position while fake ducking: the client's EyePosition goes through
	// ModifyEyePosition, which pulls it down to our crouched-posed model's head. The server fires from
	// the standing command, whose eye is origin + the predicted view offset there; on the crouched
	// commands this aims (and checks walls) from where that standing shot will be.
	bool GetShootPosition(Vector& Out) const;
	void Reset() { Active = false; CanShoot = false; SentValid = false; }

	// keeps the camera at standing height so it doesn't bob with the choke cycle
	// CalcViewZ: Setup->origin.z before the original OverrideView (the eye CalcView gave)
	void OnOverrideView(CViewSetup* Setup, float CalcViewZ);

	static constexpr int ChokeLimit = 14;          // + the one sent = 15 = MAX_NEW_COMMANDS per packet
	static constexpr float StandingEnough = 0.03f; // a duck amount this low counts as standing (0.5 units)

private:
	bool Active = false;
	bool CanShoot = false;      // this command is the batch's standing one
	bool StoodThisBatch = false;
	float Predicted = 0.f;      // duck amount after this command
	float SentAmount = 0.f;
	bool SentValid = false;
};

FakeDuck* GetFakeDuck();
