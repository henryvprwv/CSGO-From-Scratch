#pragma once

class CViewSetup;
class IGameEvent;

class Weather
{
public:
	void OnFrameStage(int Stage);
	void OnView(const CViewSetup* View);
	void OnEvent(IGameEvent* Event);
	void Shutdown();
};

Weather* GetWeather();
