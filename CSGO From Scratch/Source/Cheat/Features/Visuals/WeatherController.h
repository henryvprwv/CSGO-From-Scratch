#pragma once

#include "WeatherEffects.h"
#include <array>
#include <random>
#include <vector>

struct WeatherOptions
{
	bool Enabled = false;
	int Type = 0; // rain, snow, thunderstorm
	float Density = 1.f;
	int LightningFrequency = 4;
	bool LightningOnKill = false;
	float Volume = 0.6f;
};

struct WeatherFrame
{
	bool InGame = false;
	std::uintptr_t World = 0;
	int Player = 0;
	double Time = 0;
	float Delta = 0;
	float GameTime = 0;
	Vector Camera{};
	float Yaw = 0;
};

// C++ port of the supplied "Weather by Onii" Lua script.
class WeatherController
{
public:
	explicit WeatherController(IWeatherEffects& Effects, unsigned Seed = 0x57454154u) : Fx(Effects), Rng(Seed) {}
	void Update(const WeatherOptions& Options, const WeatherFrame& Frame);
	void Kill(const WeatherOptions& Options, const WeatherFrame& Frame, const Vector& Victim, int VictimIndex);
	void ForgetLevel();
	void Shutdown();

private:
	struct Loop { const char* Sample; int Guid = 0; float Level = 0; float SentLevel = 0; double CheckAt = 0; };
	struct Emitter
	{
		WeatherEffect Effect;
		std::array<Vector, 3> Points{};
		double CheckAt = 0;
		double RetryAt = 0;
	};
	struct Strike { Vector Top{}, Ground{}, Light{}; float Radius = 0; int Exponent = 0; };
	enum class Action { Flash, Thunder };
	struct Scheduled { double Time; Action Kind; Strike Data; float Duration = 0; const char* Sample = nullptr; float Level = 0; };
	void ClearPrecipitation();
	void StopLoops();
	void UpdateLoops(bool Wanted, bool CanStart, const WeatherOptions&, const WeatherFrame&);
	bool UpdatePrecipitation(const WeatherOptions&, const WeatherFrame&);
	void PrepareLightning();
	void StrikeAt(const Vector& Ground, float Top, float LightZ, float Distance, const WeatherOptions&, const WeatherFrame&);
	void BoltFlash(const Strike&, float Duration, const WeatherFrame&);
	void RunScheduled(const WeatherFrame&);
	float Random(float Min, float Max);

	IWeatherEffects& Fx;
	std::mt19937 Rng;
	std::uintptr_t World = 0;
	double LastTime = -1;
	float LastGameTime = -1;
	int Kind = -1;
	std::array<Emitter, 2> Precipitation{}; // outer and near
	double NextPointUpdate = 0;
	std::array<Loop, 2> Loops{{ { "ambient/weather/aztec_rain_lp_01.wav" }, { "ambient/weather/aztec_int_rain_lp_01.wav" } }};
	bool Covered = false;
	bool ClearRoofSample = false;
	bool LightningPrepared = false;
	double RoofCheck = 0;
	double IdleRoofCheck = 0;
	Vector RoofPosition{};
	double NextStrike = 0;
	double EffectCleanupAt = 0;
	std::vector<Scheduled> Pending;
	std::vector<WeatherEffect> Bolts;
	std::vector<int> Thunder;
};
