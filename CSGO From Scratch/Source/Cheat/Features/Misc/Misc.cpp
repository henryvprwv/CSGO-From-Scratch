#include "Misc.h"
#include <string>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>

Misc* GetMisc()
{
	static Misc GMisc{};
	return &GMisc;
}

void Misc::OnFireGameEvent(IGameEvent* Event)
{
	if (GetConfig()->Misc.KillHealthShotEffect && !strcmp(Event->GetName(), "player_death"))
		this->HealthShotHitmarker(Event);

	this->BulletTracers(Event);
}

void Misc::OnRoundEvent(IGameEvent* Event)
{
	if (!strcmp(Event->GetName(), "round_freeze_end"))
	{
		FreezeTime = false;
		return;
	}

	// round_start (sent when freeze time starts; with mp_freezetime 0 round_freeze_end follows at once)
	FreezeTime = true;
	if (GetConfig()->Misc.AutoBuy)
		this->AutoBuy();
}

// "buy" is a server command (CCSPlayer::ClientCommand). Names of the other team's guns just fail,
// so both are sent where T and CT have their own version.
void Misc::AutoBuy()
{
	const auto& S = GetConfig()->Misc;
	std::string Cmd;
	auto Buy = [&](const char* Item) { Cmd += "buy "; Cmd += Item; Cmd += "; "; };

	switch (S.BuyPrimary)
	{
	case 1: Buy("awp"); break;
	case 2: Buy("ssg08"); break;
	case 3: Buy("scar20"); Buy("g3sg1"); break;
	case 4: Buy("ak47"); Buy("m4a1"); break;
	case 5: Buy("sg556"); Buy("aug"); break;
	default: break;
	}

	if (S.BuyArmor) { Buy("vesthelm"); Buy("vest"); }

	switch (S.BuySecondary)
	{
	case 1: Buy("deagle"); break;
	case 2: Buy("elite"); break;
	case 3: Buy("p250"); break;
	case 4: Buy("tec9"); Buy("fiveseven"); break;
	default: break;
	}

	if (S.BuyTaser) Buy("taser");
	if (S.BuyDefuser) Buy("defuser");
	if (S.BuyHE) Buy("hegrenade");
	if (S.BuyMolotov) { Buy("molotov"); Buy("incgrenade"); }
	if (S.BuySmoke) Buy("smokegrenade");
	if (S.BuyFlash) Buy("flashbang");

	if (!Cmd.empty())
		GetInterfaces()->Engine->ClientCmdUnrestricted(Cmd.c_str());
}

void Misc::HealthShotHitmarker(IGameEvent* Event)
{
	if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("attacker")) == GetInterfaces()->Engine->GetLocalPlayer())
		CEntity::GetLocalPlayer()->HealthShotExpTime() = GetInterfaces()->GlobalVars->CurrentTime + 1.f;
}

void Misc::BulletTracers(IGameEvent* Event)
{
	static Vector ImpactPos;
	static float ImpactTime;
	static Vector EyePos;

	if (!strcmp(Event->GetName(), "bullet_impact"))
	{
		if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("userid")) != GetInterfaces()->Engine->GetLocalPlayer()) return;
		ImpactPos.X = Event->GetFloat("x");
		ImpactPos.Y = Event->GetFloat("y");
		ImpactPos.Z = Event->GetFloat("z");
		ImpactTime = GetInterfaces()->GlobalVars->CurrentTime;
		EyePos = CEntity::GetLocalPlayer()->GetEyePosition();
	}

	if (!strcmp(Event->GetName(), "player_death"))
	{
		if (GetInterfaces()->Engine->GetPlayerForUserID(Event->GetInt("attacker")) != GetInterfaces()->Engine->GetLocalPlayer()) return;
		VecBulletTracers.push_back({ ImpactPos, EyePos, ImpactTime });
	}

}

void Misc::DrawBulletTracers()
{
	const auto& Settings = GetConfig()->Misc;

	if (!Keybinds::IsOn(Settings.BulletTracers, Settings.BulletTracersBind))
	{
		VecBulletTracers.clear();
		return;
	}

	if (VecBulletTracers.empty()) return;

	float CurrentTime = GetInterfaces()->GlobalVars->CurrentTime;

	std::erase_if(VecBulletTracers, [CurrentTime](const auto& Impact) {return Impact.ImpactTime + 2.f < CurrentTime;});

	for (auto Impact : VecBulletTracers)
	{
		Vector EyeScreenPos;
		GetInterfaces()->DebugOverlay->ScreenPosition(Impact.EyePos, EyeScreenPos);

		Vector ImpactScreenPos;
		GetInterfaces()->DebugOverlay->ScreenPosition(Impact.ImpactPos, ImpactScreenPos);

		GetInterfaces()->Surface->DrawSetColor(static_cast<int>(Settings.TracerColor[0] * 255.f), static_cast<int>(Settings.TracerColor[1] * 255.f),
			static_cast<int>(Settings.TracerColor[2] * 255.f), static_cast<int>(Settings.TracerColor[3] * 255.f));

		GetInterfaces()->Surface->DrawLine(EyeScreenPos.X, EyeScreenPos.Y, ImpactScreenPos.X, ImpactScreenPos.Y);
	}
}

// FIX move to math
float Approach(float target, float value, float speed)
{
	float delta = target - value;

	if (delta > speed)
		value += speed;
	else if (delta < -speed)
		value -= speed;
	else
		value = target;

	return value;
}

void Misc::GrenadePrediction(CUserCmd* Cmd)
{
	auto pLocal = CEntity::GetLocalPlayer();

	auto CurrentWeapon = pLocal->GetActiveWeapon();

	if (CurrentWeapon->GetWeaponType() != WEAPONTYPE_GRENADE) return;

	auto ThrowAngle = Cmd->ViewAngles;

	if (!CurrentWeapon->IsPinPulled()) return;

	bool PrimaryHeld = Cmd->Buttons & IN_ATTACK;
	bool SecondaryHeld = Cmd->Buttons & IN_ATTACK2;

	float IdealThrowStrength;
	float ThrowStrength = 1.f; // CHECK if 1.f is the actual val

	if (PrimaryHeld || SecondaryHeld)
	{
		IdealThrowStrength = 0.5f;
		if (PrimaryHeld) IdealThrowStrength += 0.5f;
		if (SecondaryHeld) IdealThrowStrength -= 0.5f;


		ThrowStrength = Approach(IdealThrowStrength, ThrowStrength, GetInterfaces()->GlobalVars->FrameTime * 1.3f);
	}
}
