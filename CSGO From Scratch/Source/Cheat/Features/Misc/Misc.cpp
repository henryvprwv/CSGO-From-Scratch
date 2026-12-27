#include "Misc.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>
#include <iostream>

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CUserCmd.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/NetVars/NetVars.h>
#include <Volvo/Classes/CClientClass.h>

namespace
{
	constexpr std::size_t MaxPendingTracers = 32;
	constexpr std::size_t MaxHitMarkers = 24;
	constexpr float HitMarkerLifetime = 0.30f;

	void DrawHitMarker(ISurface& Surface, int X, int Y, int Alpha)
	{
		constexpr int Gap = 4;
		constexpr int Reach = 9;
		Surface.DrawSetColor(255, 255, 255, Alpha);
		Surface.DrawLine(X - Reach, Y - Reach, X - Gap, Y - Gap);
		Surface.DrawLine(X + Reach, Y - Reach, X + Gap, Y - Gap);
		Surface.DrawLine(X - Reach, Y + Reach, X - Gap, Y + Gap);
		Surface.DrawLine(X + Reach, Y + Reach, X + Gap, Y + Gap);
	}

	void PlayCombatSound(const IGameEvent& Event)
	{
		const auto& Settings = GetConfig()->Misc;
		if (!Settings.Sounds) return;

		const std::string_view Name = Event.GetName();
		const bool Kill = Name == "player_death" && Settings.KillSound;
		const bool Hit = Name == "player_hurt" && Settings.HitSound
			&& (Event.GetInt("dmg_health") > 0 || Event.GetInt("dmg_armor") > 0)
			&& (!Settings.KillSound || Event.GetInt("health") > 0);
		if (!Kill && !Hit) return;

		const int Attacker = Event.GetInt("attacker");
		const int Victim = Event.GetInt("userid");
		if (Attacker <= 0 || Victim <= 0 || Attacker == Victim) return;

		const auto Engine = GetInterfaces()->Engine;
		const int LocalPlayer = Engine->GetLocalPlayer();
		if (LocalPlayer <= 0 || Engine->GetPlayerForUserID(Attacker) != LocalPlayer) return;

		Misc::PlaySoundChoice(Kill ? Settings.KillSoundChoice : Settings.HitSoundChoice);
	}

	std::string_view EventWeapon(const IGameEvent* Event)
	{
		std::string_view Weapon = Event->GetString("weapon");
		if (Weapon.starts_with("weapon_")) Weapon.remove_prefix(7);
		return Weapon;
	}

	// Verify the stock BeamPoints layout before using the client's reusable effect object.
	struct BeamPointData
	{
		int Model, Halo, StartFrame, FrameRate;
		float Life, Width, EndWidth;
		int FadeLength;
		float Amplitude;
		int Red, Green, Blue, Brightness, Speed, Flags;
		Vector From, To;
	};
	static_assert(sizeof(BeamPointData) == 84);

	struct BeamPointsEvent
	{
		void* (*Create)();
		std::uint32_t Offset;
	};

	std::optional<BeamPointsEvent> FindBeamPointsEvent()
	{
		const auto& Offsets = GetNetVars()->Data;
		const auto Model = Offsets.find(FNV::HashConst("CTEBeamPoints->m_nModelIndex"));
		if (Model == Offsets.end() || Model->second == 0) return std::nullopt;

		struct Field { std::uint32_t Key; std::size_t Offset; };
		constexpr Field Fields[] = {
			{ FNV::HashConst("CTEBeamPoints->m_nHaloIndex"), offsetof(BeamPointData, Halo) },
			{ FNV::HashConst("CTEBeamPoints->m_nStartFrame"), offsetof(BeamPointData, StartFrame) },
			{ FNV::HashConst("CTEBeamPoints->m_nFrameRate"), offsetof(BeamPointData, FrameRate) },
			{ FNV::HashConst("CTEBeamPoints->m_fLife"), offsetof(BeamPointData, Life) },
			{ FNV::HashConst("CTEBeamPoints->m_fWidth"), offsetof(BeamPointData, Width) },
			{ FNV::HashConst("CTEBeamPoints->m_fEndWidth"), offsetof(BeamPointData, EndWidth) },
			{ FNV::HashConst("CTEBeamPoints->m_nFadeLength"), offsetof(BeamPointData, FadeLength) },
			{ FNV::HashConst("CTEBeamPoints->m_fAmplitude"), offsetof(BeamPointData, Amplitude) },
			{ FNV::HashConst("CTEBeamPoints->r"), offsetof(BeamPointData, Red) },
			{ FNV::HashConst("CTEBeamPoints->g"), offsetof(BeamPointData, Green) },
			{ FNV::HashConst("CTEBeamPoints->b"), offsetof(BeamPointData, Blue) },
			{ FNV::HashConst("CTEBeamPoints->a"), offsetof(BeamPointData, Brightness) },
			{ FNV::HashConst("CTEBeamPoints->m_nSpeed"), offsetof(BeamPointData, Speed) },
			{ FNV::HashConst("CTEBeamPoints->m_nFlags"), offsetof(BeamPointData, Flags) },
			{ FNV::HashConst("CTEBeamPoints->m_vecStartPoint"), offsetof(BeamPointData, From) },
			{ FNV::HashConst("CTEBeamPoints->m_vecEndPoint"), offsetof(BeamPointData, To) },
		};
		for (const auto& Field : Fields)
		{
			const auto Found = Offsets.find(Field.Key);
			if (Found == Offsets.end() || Found->second != Model->second + Field.Offset) return std::nullopt;
		}

		for (const auto* Class = GetInterfaces()->Client->GetAllClasses(); Class; Class = Class->Next)
		{
			if (Class->CreateEventFn && Class->NetworkName && std::strcmp(Class->NetworkName, "CTEBeamPoints") == 0)
				return BeamPointsEvent{ reinterpret_cast<void* (*)()>(Class->CreateEventFn), Model->second };
		}
		return std::nullopt;
	}

	void DrawStockBeam(const BeamPointsEvent& Factory, const BeamPointData& Beam)
	{
		const auto Event = Factory.Create();
		if (!Event) return;
		constexpr int GetDataTableBasePtr = 12;
		const auto Data = GetMemory()->Call<std::byte*>(Event, GetDataTableBasePtr);
		if (!Data) return;
		const auto Fields = Data + Factory.Offset;

		std::array<std::byte, sizeof(BeamPointData)> Original{};
		std::memcpy(Original.data(), Fields, Original.size());
		std::memcpy(Fields, &Beam, sizeof Beam);
		constexpr int PostDataUpdate = 7;
		constexpr int DataUpdateCreated = 0;
		GetMemory()->Call<void>(Event, PostDataUpdate, DataUpdateCreated);
		std::memcpy(Fields, Original.data(), Original.size());
	}

	int BeamChannel(float Value)
	{
		return std::isfinite(Value) ? static_cast<int>(std::clamp(Value, 0.f, 1.f) * 255.f) : 0;
	}
}

Misc* GetMisc()
{
	static Misc GMisc{};
	return &GMisc;
}

void Misc::PlaySoundChoice(int Choice)
{
	if (Choice >= 0 && Choice < static_cast<int>(std::size(MiscSoundChoices)))
		GetInterfaces()->Surface->PlayUiSound(MiscSoundChoices[Choice].File);
}

void Misc::OnFireGameEvent(IGameEvent* Event)
{
	if (GetConfig()->Misc.KillHealthShotEffect && !strcmp(Event->GetName(), "player_death"))
		this->HealthShotHitmarker(Event);

	PlayCombatSound(*Event);
	RecordHitMarker(*Event);
	this->RecordBulletTracer(Event);
}

void Misc::RecordHitMarker(const IGameEvent& Event)
{
	const auto& Settings = GetConfig()->Misc;
	if (!Settings.Sounds || (!Settings.WorldHitMarker && !Settings.ScreenHitMarker)) return;
	if (std::strcmp(Event.GetName(), "player_hurt") != 0) return;
	if (Event.GetInt("dmg_health") <= 0 && Event.GetInt("dmg_armor") <= 0) return;

	const int Attacker = Event.GetInt("attacker");
	const int Victim = Event.GetInt("userid");
	if (Attacker <= 0 || Victim <= 0 || Attacker == Victim) return;
	const auto I = GetInterfaces();
	const int LocalPlayer = I->Engine->GetLocalPlayer();
	if (LocalPlayer <= 0 || I->Engine->GetPlayerForUserID(Attacker) != LocalPlayer) return;

	HitMarker Marker{ std::nullopt, I->GlobalVars->RealTime };
	if (Settings.WorldHitMarker)
	{
		const int Index = I->Engine->GetPlayerForUserID(Victim);
		if (Index >= 1 && Index <= I->GlobalVars->MaxClients)
		{
			if (const auto Player = I->EntityList->GetClientEntity(Index))
			{
				const float Height = Event.GetInt("hitgroup") == HITGROUP_HEAD ? 1.f : 0.65f;
				Marker.Position = Player->GetAbsOrigin() + Player->GetViewOffset() * Height;
			}
		}
	}
	if (!Marker.Position && !Settings.ScreenHitMarker) return;
	if (HitMarkers.size() == MaxHitMarkers) HitMarkers.erase(HitMarkers.begin());
	HitMarkers.push_back(Marker);
}

void Misc::DrawHitMarkers()
{
	if (HitMarkers.empty()) return;
	const auto& Settings = GetConfig()->Misc;
	const auto I = GetInterfaces();
	if (!Settings.Sounds || (!Settings.WorldHitMarker && !Settings.ScreenHitMarker) || !I->Engine->IsInGame())
	{
		HitMarkers.clear();
		return;
	}

	const float Time = I->GlobalVars->RealTime;
	std::erase_if(HitMarkers, [Time](const HitMarker& Marker)
	{
		return Time < Marker.Time || Time - Marker.Time >= HitMarkerLifetime;
	});
	if (HitMarkers.empty()) return;

	int Width = 0, Height = 0;
	I->Engine->GetScreenSize(Width, Height);
	if (Width <= 0 || Height <= 0) return;
	const auto Alpha = [Time](const HitMarker& Marker)
	{
		return static_cast<int>(255.f * (1.f - (Time - Marker.Time) / HitMarkerLifetime));
	};
	if (Settings.WorldHitMarker)
	{
		for (const auto& Marker : HitMarkers)
		{
			Vector Screen;
			if (!Marker.Position || I->DebugOverlay->ScreenPosition(*Marker.Position, Screen) != 0) continue;
			if (Screen.X >= 0.f && Screen.X < Width && Screen.Y >= 0.f && Screen.Y < Height)
				DrawHitMarker(*I->Surface, static_cast<int>(Screen.X), static_cast<int>(Screen.Y), Alpha(Marker));
		}
	}
	if (Settings.ScreenHitMarker)
		DrawHitMarker(*I->Surface, Width / 2, Height / 2, Alpha(HitMarkers.back()));
}

void Misc::OnRoundEvent(IGameEvent* Event)
{
	const std::string_view Name = Event->GetName();
	if (Name == "round_freeze_end")
	{
		FreezeTime = false;
		return;
	}

	if (Name != "round_start")
	{
		AutoBuyPending = false;
		return;
	}

	// round_start (sent when freeze time starts; with mp_freezetime 0 round_freeze_end follows at once)
	FreezeTime = true;
	HitMarkers.clear();
	LastTracerShot.reset();
	PendingTracers.clear();
	AutoBuyPending = GetConfig()->Misc.AutoBuy;
}

void Misc::UpdateAutoBuy()
{
	if (!AutoBuyPending) return;

	const auto I = GetInterfaces();
	if (!GetConfig()->Misc.AutoBuy || !I->Engine->IsInGame())
	{
		AutoBuyPending = false;
		return;
	}

	const auto Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;
	const int Team = Local->GetTeam();
	if (Team != 2 && Team != 3) return;

	if (!Local->IsInBuyZone())
	{
		const float BuyAnywhere = I->ReadCvarFloat("mp_buy_anywhere").value_or(0.f);
		if (BuyAnywhere != 1.f && BuyAnywhere != static_cast<float>(Team)) return;
	}

	AutoBuyPending = false;
	AutoBuy();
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

	switch (S.BuySecondary)
	{
	case 1: Buy("deagle"); break;
	case 2: Buy("elite"); break;
	case 3: Buy("p250"); break;
	case 4: Buy("tec9"); Buy("fiveseven"); break;
	default: break;
	}

	if (S.BuyArmor) { Buy("vesthelm"); Buy("vest"); }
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

void Misc::RecordBulletTracer(IGameEvent* Event)
{
	const auto& Settings = GetConfig()->Misc;
	if (!Keybinds::IsOn(Settings.BulletTracers, Settings.BulletTracersBind)) return;
	const char* Name = Event->GetName();
	const bool WeaponFire = std::strcmp(Name, "weapon_fire") == 0;
	const bool Hurt = std::strcmp(Name, "player_hurt") == 0;
	if (!WeaponFire && !Hurt && std::strcmp(Name, "bullet_impact") != 0) return;
	if (Hurt && !Settings.TracerHitsOnly) return;

	const auto Interfaces = GetInterfaces();
	const int ShooterID = Event->GetInt(Hurt ? "attacker" : "userid");
	const int Shooter = Interfaces->Engine->GetPlayerForUserID(ShooterID);
	if (Shooter <= 0 || Shooter != Interfaces->Engine->GetLocalPlayer()) return;
	const float Time = Interfaces->GlobalVars->CurrentTime;
	const bool RecentShot = LastTracerShot && Time >= LastTracerShot->Time && Time - LastTracerShot->Time < 0.5f;

	if (Hurt)
	{
		const int VictimID = Event->GetInt("userid");
		if (!RecentShot || VictimID <= 0 || VictimID == ShooterID || LastTracerShot->Weapon.empty()
			|| LastTracerShot->Weapon != EventWeapon(Event)
			|| (Event->GetInt("dmg_health") <= 0 && Event->GetInt("dmg_armor") <= 0)) return;
		LastTracerShot->Confirmed = true;
	}
	else
	{
		const auto Local = CEntity::GetLocalPlayer();
		if (!Local) return;
		Vector Forward, Right;
		Vector::AngleVectors(Interfaces->Engine->GetViewAngles(), &Forward, &Right);
		const Vector Origin = Local->GetEyePosition() + Forward * 9.f + Right * 4.f - Vector{ 0.f, 0.f, 3.f };

		if (WeaponFire)
		{
			LastTracerShot = TracerShot{ Origin, Time, std::string(EventWeapon(Event)) };
			return;
		}

		const Vector Impact{ Event->GetFloat("x"), Event->GetFloat("y"), Event->GetFloat("z") };
		const Vector Start = RecentShot ? LastTracerShot->Origin : Origin;
		const float LengthSqr = (Impact - Start).LengthSqr();
		if (!std::isfinite(LengthSqr) || LengthSqr < 1.f) return;
		if (!Settings.TracerHitsOnly)
		{
			if (PendingTracers.size() < MaxPendingTracers) PendingTracers.push_back({ Start, Impact, false });
			return;
		}
		if (!RecentShot) return;
		LastTracerShot->Impact = Impact;
	}

	// The hurt and impact can arrive in either order. Emit once both belong to this shot.
	if (LastTracerShot->Confirmed && LastTracerShot->Impact && !LastTracerShot->Queued
		&& PendingTracers.size() < MaxPendingTracers)
	{
		PendingTracers.push_back({ LastTracerShot->Origin, *LastTracerShot->Impact, true });
		LastTracerShot->Queued = true;
	}
}

void Misc::EmitBulletTracers()
{
	const auto& Settings = GetConfig()->Misc;
	const auto Interfaces = GetInterfaces();
	if (!Interfaces->Engine->IsInGame() || !Keybinds::IsOn(Settings.BulletTracers, Settings.BulletTracersBind))
	{
		LastTracerShot.reset();
		PendingTracers.clear();
		return;
	}
	if (PendingTracers.empty()) return;

	static const auto Factory = FindBeamPointsEvent();
	const int Model = Interfaces->ModelInfo->GetModelIndex("sprites/physbeam.vmt");
	const float* Color = Settings.TracerColor;
	const int Brightness = BeamChannel(Color[3]);
	if (Factory && Model > 0 && Brightness > 0)
	{
		for (const auto& Tracer : PendingTracers)
		{
			if (Settings.TracerHitsOnly && !Tracer.Confirmed) continue;
			const BeamPointData Glow{ Model, -1, 0, 160, 0.52f, 3.2f, 1.1f, 0, 1.8f,
				BeamChannel(Color[0]), BeamChannel(Color[1]), BeamChannel(Color[2]), Brightness / 2,
				42, 0, Tracer.From, Tracer.To };
			DrawStockBeam(*Factory, Glow);

			BeamPointData Core = Glow;
			Core.Life = 0.32f;
			Core.Width = 1.3f;
			Core.EndWidth = 0.45f;
			Core.Amplitude = 0.25f;
			Core.Brightness = Brightness;
			Core.Speed = 74;
			DrawStockBeam(*Factory, Core);
		}
	}
	PendingTracers.clear();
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
