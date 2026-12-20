#include "FakeDuck.h"

#include <algorithm>

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Interfaces/Interfaces.h>
#include <Features/AntiAim/FakeLag.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CViewSetup.h>
#include <Volvo/Interfaces/IInput.h>
#include <cmath>

namespace
{
	constexpr float StandingViewZ = 64.f;          // VEC_VIEW, g_CSViewVectors (cs_gamerules.cpp)
	constexpr float NeverFinish = 0.999f;          // a duck command must not take the amount to 1
	constexpr short WeaponRevolver = 64;           // holds IN_ATTACK to cock: leave it alone

	bool IsGun(int WeaponType)
	{
		switch (WeaponType)
		{
		case WEAPONTYPE_PISTOL: case WEAPONTYPE_SUBMACHINEGUN: case WEAPONTYPE_RIFLE:
		case WEAPONTYPE_SHOTGUN: case WEAPONTYPE_SNIPER_RIFLE: case WEAPONTYPE_MACHINEGUN:
		case WEAPONTYPE_TASER:
			return true;
		default:
			return false;
		}
	}
}

FakeDuck* GetFakeDuck()
{
	static FakeDuck GFakeDuck{};
	return &GFakeDuck;
}

void FakeDuck::OnCreateMove(CUserCmd* Cmd)
{
	const bool WasActive = Active;
	Active = false;
	CanShoot = false;

	const auto& S = GetConfig()->FakeDuck;
	if (!Keybinds::IsOn(S)) return;

	auto Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	// in the air there's nothing to fake, and ladders / noclip don't duck
	const int MoveType = Local->GetMoveType();
	if (MoveType == MOVETYPE_LADDER || MoveType == MOVETYPE_NOCLIP) return;
	if (!(Local->GetFlags() & FL_ONGROUND)) return;

	Active = true;
	Cmd->Buttons |= IN_BULLRUSH;

	const int Choked = GetFakeLag()->GetChokedCommands();
	if (Choked == 0 || !WasActive) StoodThisBatch = false;   // a new batch

	const float Tick = GetInterfaces()->GlobalVars->IntervalPerTick;
	float Speed = Local->GetDuckSpeed();
	if (!(Speed > 0.f && Speed <= 8.f)) Speed = 8.f;   // CS_PLAYER_DUCK_SPEED_IDEAL
	const float Up = (std::max)(1.5f, Speed) * Tick;
	const float Down = Speed * 0.8f * Tick;

	const float Amount = std::clamp(Local->GetDuckAmount(), 0.f, 1.f);

	// stand-up phase, until the batch's standing command
	if (!StoodThisBatch)
	{
		Cmd->Buttons &= ~IN_DUCK;
		Predicted = (std::max)(0.f, Amount - Up);
		if (Predicted <= StandingEnough)
		{
			StoodThisBatch = true;
			CanShoot = true;
		}
		return;
	}

	// crouch phase: hold duck, but never let it finish (one command of release if it would)
	if (Amount + Down >= NeverFinish)
	{
		Cmd->Buttons &= ~IN_DUCK;
		Predicted = (std::max)(0.f, Amount - Up);
		return;
	}

	Cmd->Buttons |= IN_DUCK;
	Predicted = Amount + Down;
}

void FakeDuck::FilterAttack(CUserCmd* Cmd)
{
	if (!Active || CanShoot || !GetConfig()->FakeDuck.ShootAtTop) return;
	if (!(Cmd->Buttons & IN_ATTACK)) return;

	auto Local = CEntity::GetLocalPlayer();
	CEntity* Weapon = Local ? Local->GetActiveWeapon() : nullptr;
	if (!Weapon || !IsGun(Weapon->GetWeaponType()) || Weapon->GetItemDefinitionIndex() == WeaponRevolver) return;

	// not yet: the shot would leave from crouched height. The aimbot tries again next command.
	Cmd->Buttons &= ~IN_ATTACK;
}

bool FakeDuck::ShouldSend() const
{
	// on the 15th command whatever the engine wanted: one more would not fit in the packet
	// (MAX_NEW_COMMANDS) and the server would never run it
	return GetFakeLag()->GetChokedCommands() >= ChokeLimit;
}

void FakeDuck::OnSendDecided(bool Sent)
{
	if (!Active)
	{
		SentValid = false;
		return;
	}

	if (Sent)
	{
		SentAmount = Predicted;
		SentValid = true;
	}
}

bool FakeDuck::GetSentAmount(float& Out) const
{
	if (!Active || !SentValid) return false;
	Out = SentAmount;
	return true;
}

bool FakeDuck::GetShootPosition(Vector& Out) const
{
	if (!Active) return false;

	auto Local = CEntity::GetLocalPlayer();
	if (!Local) return false;

	// origin doesn't move when ducking on the ground (VEC_DUCK_HULL_MIN == VEC_HULL_MIN)
	Out = Local->GetAbsOrigin();
	const bool AtTop = GetConfig()->FakeDuck.ShootAtTop;
	Out.Z += (AtTop && !CanShoot) ? StandingViewZ : Local->GetViewOffset().Z;
	return true;
}

// Called after ClientModeShared::OverrideView, so Setup holds the final camera.
//
// The camera's height comes from C_CSPlayer::CalcView in both views: first person uses it as is, third
// person keeps its z (ClientModeShared::OverrideView: origin.z = the CalcView z, then the camera offset).
// CalcView runs ModifyEyePosition, which pulls the eye down to the model's head bone while the model
// is crouched, and our model is posed crouched (FrameStageNotify). In third person too: our thirdperson
// flag is off while CalcView runs (it's set again in OverrideView). So the eye's height is replaced
// outright: feet (interpolated render origin) + standing eye height, minus what CalcView gave.
// The viewmodel was placed from the old first-person camera (CalcViewModelView runs before
// OverrideView), so it is moved up by the same amount.
void FakeDuck::OnOverrideView(CViewSetup* Setup, float CalcViewZ)
{
	if (!Active || !Setup || !GetConfig()->FakeDuck.FixView) return;

	auto I = GetInterfaces();
	auto Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	const float Shift = Local->GetAbsOrigin().Z + StandingViewZ - CalcViewZ;
	if (!std::isfinite(Shift) || std::fabs(Shift) > 32.f) return;   // something else owns the camera
	Setup->origin.Z += Shift;

	const bool ThirdPerson = I->Input && I->Input->CameraInThirdPerson;
	if (ThirdPerson || std::fabs(Shift) < 0.01f) return;

	// The viewmodel: its local origin (m_vecOrigin, it has no parent) and the absolute origin its bones
	// are built from. Next frame CalcViewModelView sets the local origin again, which marks the absolute
	// one dirty, so nothing builds up.
	if (CEntity* ViewModel = I->EntityList->GetClientEntityFromHandle(Local->ViewModelHandle()))
	{
		Vector& Abs = const_cast<Vector&>(ViewModel->GetAbsOrigin());
		Abs.Z += Shift;
		ViewModel->GetNetworkOrigin().Z += Shift;
	}
}
