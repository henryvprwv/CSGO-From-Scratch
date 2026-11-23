#pragma once

#include <Core/Interfaces/Interfaces.h>

class Events : public IGameEventListener2
{
public:
	bool OnInit();
	void OnShutdown();
    void FireGameEvent(IGameEvent* event) override;
	int GetEventDebugID(void) override;
};

Events* GetEvents();