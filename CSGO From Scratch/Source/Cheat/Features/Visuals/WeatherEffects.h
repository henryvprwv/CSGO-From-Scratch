#pragma once

#include <cstdint>
#include <span>
#include <Volvo/Classes/Vector.h>

struct WeatherEffect
{
	std::uintptr_t Address = 0;
	std::uintptr_t Vtable = 0;
	bool Gone = false;
	explicit operator bool() const { return Address != 0 && !Gone; }
};

// The controller is independent of the game's private particle ABI.
class IWeatherEffects
{
public:
	virtual ~IWeatherEffects() = default;
	virtual bool Ready() = 0;
	virtual bool AllowPrecipitation(bool Enabled) = 0;
	virtual WeatherEffect Spawn(const char* Name, const Vector& Position) = 0;
	virtual bool Alive(WeatherEffect& Effect) = 0;
	virtual bool SetPoints(WeatherEffect& Effect, int First, std::span<const Vector> Positions) = 0;
	virtual void Stop(WeatherEffect& Effect, bool RemoveParticles) = 0;
	virtual void PrepareLightning() = 0;
	virtual void Flash(const Vector& Position, float Radius, int Exponent, float Duration, float GameTime) = 0;
	virtual float Trace(const Vector& From, const Vector& To, int SkipEntity) = 0;
	virtual int Play(const char* Sample, float Volume) = 0;
	virtual bool Playing(int Guid) = 0;
	virtual void StopSound(int Guid) = 0;
	virtual void Volume(int Guid, float Level) = 0;
	virtual void ForgetLevel() = 0;
	virtual void Shutdown() = 0;
};

IWeatherEffects& GetEngineWeatherEffects();
