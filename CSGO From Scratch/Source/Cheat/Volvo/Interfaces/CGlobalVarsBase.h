#pragma once
#include <cstdint>

// https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/globalvars_base.h

class CGlobalVarsBase
{
public:
	float RealTime;
	std::int32_t FrameCount;
	float AbsFrameTime;
	float AbsFrameStartTime;
	float CurrentTime;
	float FrameTime;
	std::int32_t MaxClients;
	std::int32_t TickCount;
	float IntervalPerTick;
	float InterpolationAmount;
	std::int32_t FrameSimulationTicks;
	std::int32_t NetworkProtocol;
	void* SaveData;
	bool Client;
	bool RemoteClient;
	std::int32_t TimestampNetworkingBase;
	std::int32_t TimestampRandomizeWindow;
};
