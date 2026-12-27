#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/CEntity.h>

//https://github.com/RileyKun/cstrike15_src-2019/blob/a4c7aaea259319aca272839f688a3f4d9fe1cb2c/public/cdll_int.h#L299-L874

// public/inetchannelinfo.h
class INetChannelInfo
{
public:
	enum Flow { FLOW_OUTGOING = 0, FLOW_INCOMING = 1 };

	float GetLatency(int FlowType) noexcept
	{
		return GetMemory()->Call<float>(this, 9, FlowType);
	}
};

class IVEngineClient
{
public:
	constexpr void GetScreenSize(int& Width, int& Height) noexcept
	{
		GetMemory()->Call<void>(this, 5, &Width, &Height);
	}

	bool GetPlayerInfo(int EntNum, PlayerInfo* pInfo)
	{
		return GetMemory()->Call<bool>(this, 8, EntNum, pInfo);
	}

	constexpr std::int32_t GetPlayerForUserID(std::int32_t UserID) noexcept
	{
		return GetMemory()->Call<std::int32_t>(this, 9, UserID);
	}

	constexpr std::int32_t GetLocalPlayer() noexcept
	{
		return GetMemory()->Call<std::int32_t>(this, 12);
	}

	Vector GetViewAngles() noexcept
	{
		Vector ViewAngles;
		GetMemory()->Call<void>(this, 18, &ViewAngles);
		return ViewAngles;
	}

	void SetViewAngles(Vector &ViewAngles) noexcept
	{
		GetMemory()->Call<void, Vector&>(this, 19, ViewAngles);
	}

	// cdll_int.h ClientCmd_Unrestricted(const char*, bool): 115th virtual, minus the PS3-only one.
	// MSVC puts the overload declared first (this one) in the later slot.
	void ClientCmdUnrestricted(const char* Command) noexcept
	{
		GetMemory()->Call<void>(this, 114, Command, false);
	}

	bool IsInGame() noexcept
	{
		return GetMemory()->Call<bool>(this, 26);
	}

	const char* GetLevelName() noexcept
	{
		// 53 in cdll_int.h, minus the PS3-only method before it.
		return GetMemory()->Call<const char*>(this, 52);
	}

	// 79 in cdll_int.h, minus the PS3-only method before it
	class INetChannelInfo* GetNetChannelInfo() noexcept
	{
		return GetMemory()->Call<class INetChannelInfo*>(this, 78);
	}
};
