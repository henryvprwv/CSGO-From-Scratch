#pragma once

#include <optional>
#include <string>
#include <vector>
#include <Volvo/Classes/Vector.h>

class IGameEvent;
class CUserCmd;

struct MiscSoundChoice
{
	const char* Label;
	const char* File;
};

// Saved sound selections use these indices.
inline constexpr MiscSoundChoice MiscSoundChoices[] = {
	{ "UI beep", "ui/beep07.wav" },
	{ "Deathmatch bonus", "ui/deathmatch_kill_bonus.wav" },
	{ "Counter beep", "ui/counter_beep.wav" },
	{ "Menu accept", "ui/menu_accept.wav" },
	{ "Arms Race kill", "ui/armsrace_kill_01.wav" },
	{ "Coin pickup", "ui/coin_pickup_01.wav" },
	{ "Training bell", "training/bell_impact.wav" },
};

class Misc
{
public:
	void OnFireGameEvent(IGameEvent* Event);
	static void PlaySoundChoice(int Choice);
	void DrawHitMarkers();
	void EmitBulletTracers();
	void GrenadePrediction(CUserCmd* Cmd);

	void OnRoundEvent(IGameEvent* Event);
	void UpdateAutoBuy();
	// freeze time at the start of a round (false after injecting mid-round)
	bool IsFreezeTime() const { return FreezeTime; }
private:
	void AutoBuy();
	bool FreezeTime = false;
	bool AutoBuyPending = false;

	void HealthShotHitmarker(IGameEvent* Event);
	void RecordHitMarker(const IGameEvent& Event);
	struct HitMarker { std::optional<Vector> Position; float Time; };
	std::vector<HitMarker> HitMarkers;

	void RecordBulletTracer(IGameEvent* Event);
	struct TracerShot
	{
		Vector Origin;
		float Time;
		std::string Weapon;
		std::optional<Vector> Impact;
		bool Confirmed = false;
		bool Queued = false;
	};
	struct TracerSegment { Vector From, To; bool Confirmed; };
	std::optional<TracerShot> LastTracerShot;
	std::vector<TracerSegment> PendingTracers;
};

Misc* GetMisc();
