#include "Events.h"
#include <iostream>
#include <vector>

#include <Features/Misc/Misc.h>

Events* GetEvents()
{
	static Events GEvenets{};
	return &GEvenets;
}

bool Events::OnInit()
{
	std::vector<const char*> EventsList{ "bullet_impact", "player_death"};

	if (EventsList.empty()) return true;

	for (const char* EventName : EventsList)
	{
		if (!GetInterfaces()->EventManager->AddListener(this, EventName, false)) return false;
	}

	return true;
}

void Events::OnShutdown()
{
	GetInterfaces()->EventManager->RemoveListener(this);
}

void Events::FireGameEvent(IGameEvent* Event)
{
	if (!strcmp(Event->GetName(), "player_death"))
	{
		GetMisc()->OnFireGameEvent(Event);
	}
	if (!strcmp(Event->GetName(), "bullet_impact"))
	{
		GetMisc()->OnFireGameEvent(Event);
	}
}

int Events::GetEventDebugID(void)
{
	return 42;
}
