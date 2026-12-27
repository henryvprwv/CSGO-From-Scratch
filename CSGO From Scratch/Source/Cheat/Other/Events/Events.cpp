#include "Events.h"
#include <iostream>
#include <vector>

#include <Features/Misc/Misc.h>
#include <Features/Aim/ShotLog.h>
#include <Features/Visuals/Glow.h>
#include <Features/Visuals/Weather.h>

Events* GetEvents()
{
	static Events GEvenets{};
	return &GEvenets;
}

bool Events::OnInit()
{
	std::vector<const char*> EventsList{
		"bullet_impact", "player_death", "round_start", "round_freeze_end", "weapon_fire", "player_hurt",
		"buytime_ended", "round_end", "cs_game_disconnected"
	};

	if (EventsList.empty()) return true;

	for (const char* EventName : EventsList)
	{
		if (!GetInterfaces()->EventManager->AddListener(this, EventName, false)) return false;
	}

	return true;
}

void Events::OnShutdown()
{
	GetShotLog()->RestoreConsoleFilter();
	GetInterfaces()->EventManager->RemoveListener(this);
}

void Events::FireGameEvent(IGameEvent* Event)
{
	GetShotLog()->OnEvent(Event);
	GetGlow()->OnGameEvent(*Event);
	GetWeather()->OnEvent(Event);

	const char* Name = Event->GetName();
	if (!strcmp(Name, "player_death") || !strcmp(Name, "bullet_impact") || !strcmp(Name, "weapon_fire")
		|| !strcmp(Name, "player_hurt"))
		GetMisc()->OnFireGameEvent(Event);
	if (!strcmp(Name, "round_start") || !strcmp(Name, "round_freeze_end") || !strcmp(Name, "buytime_ended")
		|| !strcmp(Name, "round_end") || !strcmp(Name, "cs_game_disconnected"))
	{
		GetMisc()->OnRoundEvent(Event);
	}
}

int Events::GetEventDebugID(void)
{
	return 42;
}
