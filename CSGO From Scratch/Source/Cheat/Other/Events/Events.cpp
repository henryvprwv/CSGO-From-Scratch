#include "Events.h"
#include <iostream>
#include <vector>

#include <Features/Misc/Misc.h>
#include <Features/Aim/ShotLog.h>

Events* GetEvents()
{
	static Events GEvenets{};
	return &GEvenets;
}

bool Events::OnInit()
{
	std::vector<const char*> EventsList{ "bullet_impact", "player_death", "round_start", "round_freeze_end", "weapon_fire", "player_hurt" };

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

	if (!strcmp(Event->GetName(), "player_death"))
	{
		GetMisc()->OnFireGameEvent(Event);
	}
	if (!strcmp(Event->GetName(), "bullet_impact"))
	{
		GetMisc()->OnFireGameEvent(Event);
	}
	if (!strcmp(Event->GetName(), "round_start") || !strcmp(Event->GetName(), "round_freeze_end"))
	{
		GetMisc()->OnRoundEvent(Event);
	}
}

int Events::GetEventDebugID(void)
{
	return 42;
}
