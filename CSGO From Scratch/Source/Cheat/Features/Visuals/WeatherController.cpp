#include "WeatherController.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
	constexpr const char* Systems[3][2] = {
		{ "rain_outer", "rain" },
		{ "snow_outer", "snow" },
		{ "rain_storm_outer", "rain_storm" }
	};
	constexpr const char* CloseThunder[] = {
		"ambient/weather/thunderstorm/lightning_strike_1.wav", "ambient/weather/thunderstorm/lightning_strike_2.wav",
		"ambient/weather/thunderstorm/lightning_strike_3.wav", "ambient/weather/thunderstorm/lightning_strike_4.wav"
	};
	constexpr const char* NearThunder[] = {
		"ambient/weather/thunderstorm/thunder_1.wav", "ambient/weather/thunderstorm/thunder_2.wav",
		"ambient/weather/thunderstorm/thunder_3.wav", "ambient/ambience/rainscapes/thunder_close01.wav",
		"ambient/ambience/rainscapes/thunder_close02.wav", "ambient/ambience/rainscapes/thunder_close03.wav",
		"ambient/ambience/rainscapes/thunder_close04.wav"
	};
	constexpr const char* FarThunder[] = {
		"ambient/weather/thunderstorm/thunder_far_away_1.wav", "ambient/weather/thunderstorm/thunder_far_away_2.wav",
		"ambient/playonce/weather/thunder_distant_01.wav", "ambient/playonce/weather/thunder_distant_02.wav",
		"ambient/weather/thunder_distant_03.wav", "ambient/weather/thunder_distant_04.wav"
	};
	float Clamp(float Value, float Min, float Max) { return std::isfinite(Value) ? std::clamp(Value, Min, Max) : Min; }
}

float WeatherController::Random(float Min, float Max)
{
	return std::uniform_real_distribution<float>(Min, Max)(Rng);
}

void WeatherController::ClearPrecipitation()
{
	for (auto& Emitter : Precipitation)
		if (Emitter.Effect) Fx.Stop(Emitter.Effect, true);
	Precipitation = {};
	NextPointUpdate = 0;
	Kind = -1;
}

void WeatherController::StopLoops()
{
	for (auto& Loop : Loops)
	{
		if (Loop.Guid) Fx.StopSound(Loop.Guid);
		Loop = { Loop.Sample };
	}
}

void WeatherController::ForgetLevel()
{
	// The engine already freed level effects and sounds. Drop handles without calling them.
	Precipitation = {};
	NextPointUpdate = 0;
	for (auto& Loop : Loops) Loop = { Loop.Sample };
	Kind = -1;
	World = 0;
	LastTime = -1;
	LastGameTime = -1;
	Covered = false;
	ClearRoofSample = false;
	LightningPrepared = false;
	RoofCheck = IdleRoofCheck = NextStrike = EffectCleanupAt = 0;
	Pending.clear();
	Bolts.clear();
	Thunder.clear();
	Fx.ForgetLevel();
}

void WeatherController::Shutdown()
{
	ClearPrecipitation();
	for (auto& Effect : Bolts) Fx.Stop(Effect, true);
	for (int Guid : Thunder) Fx.StopSound(Guid);
	StopLoops();
	Pending.clear();
	Bolts.clear();
	Thunder.clear();
	World = 0;
	LastTime = -1;
	LastGameTime = -1;
	Covered = false;
	ClearRoofSample = false;
	LightningPrepared = false;
	RoofCheck = IdleRoofCheck = NextStrike = EffectCleanupAt = 0;
	Fx.Shutdown();
}

bool WeatherController::UpdatePrecipitation(const WeatherOptions& O, const WeatherFrame& F)
{
	if (F.Time >= RoofCheck && (F.Time >= IdleRoofCheck || ClearRoofSample
		|| (F.Camera - RoofPosition).LengthSqr() >= 16.f * 16.f))
	{
		const bool HitRoof = Fx.Trace(F.Camera, F.Camera + Vector{ 0, 0, 600 }, F.Player) < 1.f;
		// Stop inner emission on entry. Confirm open sky before rebuilding the
		// emitters so tracing across a roof edge cannot repeatedly recreate them.
		if (HitRoof || ClearRoofSample || RoofCheck == 0) Covered = HitRoof;
		ClearRoofSample = Covered && !HitRoof;
		RoofCheck = F.Time + 0.25;
		IdleRoofCheck = F.Time + 1.0;
		RoofPosition = F.Camera;
	}
	const bool UpdatePoints = F.Time >= NextPointUpdate;
	if (UpdatePoints) NextPointUpdate = F.Time + 1.0 / 30.0;
	const float Radians = F.Yaw * std::numbers::pi_v<float> / 180.f;
	const Vector Forward{ std::cos(Radians), std::sin(Radians), 0 };
	constexpr float Ahead[] = { 0, 32 };
	const Vector Density{ Clamp(O.Density, 0.f, 3.f), 0, 0 };
	bool AttemptedSpawn = false;
	for (std::size_t N = 0; N < Precipitation.size(); ++N)
	{
		auto& Emitter = Precipitation[N];
		auto& Effect = Emitter.Effect;
		if (Covered && N != 0)
		{
			if (Effect) Fx.Stop(Effect, true);
			Emitter = {};
			continue;
		}

		const std::array Points{ F.Camera + Forward * Ahead[N] + Vector{ 0, 0, 180 }, F.Camera, Density };
		if (Effect)
		{
			const float EmitMovement = (Points[0] - Emitter.Points[0]).LengthSqr();
			const float CameraMovement = (Points[1] - Emitter.Points[1]).LengthSqr();
			const bool CameraJump = CameraMovement >= 96.f * 96.f;
			const bool PositionChanged = (UpdatePoints || CameraJump) && (EmitMovement >= 0.25f || CameraMovement >= 0.25f);
			const bool DensityChanged = Density.X != Emitter.Points[2].X;
			if (PositionChanged || DensityChanged)
			{
				const std::size_t First = PositionChanged ? 0 : 2;
				const std::size_t End = DensityChanged ? 3 : 2;
				if (Fx.SetPoints(Effect, static_cast<int>(First + 1), std::span(Points).subspan(First, End - First)))
				{
					std::copy(Points.begin() + First, Points.begin() + End, Emitter.Points.begin() + First);
					Emitter.CheckAt = F.Time + 0.125;
					continue;
				}
			}
			else if (F.Time < Emitter.CheckAt || Fx.Alive(Effect))
			{
				if (F.Time >= Emitter.CheckAt) Emitter.CheckAt = F.Time + 0.125;
				continue;
			}
			Effect = {};
		}
		if (AttemptedSpawn || F.Time < Emitter.RetryAt) continue;

		// Native allocation can initialize resources. Start at most one emitter per frame.
		AttemptedSpawn = true;
		Effect = Fx.Spawn(Systems[Kind][N], {});
		if (!Effect || !Fx.SetPoints(Effect, 1, Points))
		{
			Effect = {};
			Emitter.RetryAt = F.Time + 1.0;
		}
		else
		{
			Emitter.Points = Points;
			Emitter.RetryAt = 0;
			Emitter.CheckAt = F.Time + 0.125;
		}
	}
	return AttemptedSpawn;
}

void WeatherController::UpdateLoops(bool Wanted, bool CanStart, const WeatherOptions& O, const WeatherFrame& F)
{
	const float Master = Clamp(O.Volume, 0.f, 1.f);
	const float Targets[] = { Wanted ? Master * (Covered ? 0.3f : 1.f) : 0.f, Wanted && Covered ? Master : 0.f };
	const float Step = Clamp(F.Delta, 0.f, 0.25f) * 1.5f;
	for (std::size_t N = 0; N < Loops.size(); ++N)
	{
		auto& Loop = Loops[N];
		const float Target = Targets[N];
		Loop.Level = Loop.Level < Target ? std::min(Target, Loop.Level + Step) : std::max(Target, Loop.Level - Step);
		if (Loop.Level <= 0)
		{
			if (Loop.Guid) Fx.StopSound(Loop.Guid);
			Loop = { Loop.Sample };
			continue;
		}
		if (Loop.Guid && F.Time >= Loop.CheckAt)
		{
			if (!Fx.Playing(Loop.Guid)) Loop.Guid = 0;
			Loop.CheckAt = F.Time + 0.5;
		}
		if (!Loop.Guid && CanStart && F.Time >= Loop.CheckAt)
		{
			Loop.Guid = Fx.Play(Loop.Sample, Loop.Level);
			Loop.SentLevel = Loop.Level;
			Loop.CheckAt = F.Time + (Loop.Guid ? 0.5 : 1.0);
			CanStart = false;
		}
		else if (Loop.Guid && Loop.SentLevel != Loop.Level
			&& (std::abs(Loop.SentLevel - Loop.Level) >= 0.03f || Loop.Level == Target))
		{
			Fx.Volume(Loop.Guid, Loop.Level);
			Loop.SentLevel = Loop.Level;
		}
	}
}

void WeatherController::PrepareLightning()
{
	if (LightningPrepared || !Fx.Ready()) return;
	Fx.PrepareLightning();
	LightningPrepared = true;
}

void WeatherController::BoltFlash(const Strike& Strike, float Duration, const WeatherFrame& F)
{
	auto Bolt = Fx.Spawn("storm_lightning_01", Strike.Top);
	if (Bolt && Fx.SetPoints(Bolt, 1, std::span(&Strike.Ground, 1))) Bolts.push_back(Bolt);
	Fx.Flash(Strike.Light, Strike.Radius, Strike.Exponent, Duration, F.GameTime);
}

void WeatherController::StrikeAt(const Vector& Ground, float Top, float LightZ, float Distance,
	const WeatherOptions& O, const WeatherFrame& F)
{
	if (Pending.size() > 128 || Bolts.size() > 128) return;
	PrepareLightning();
	const float Strength = std::max(0.f, 1.f - Distance / 3000.f);
	Strike S{ { Ground.X, Ground.Y, Top }, Ground, { Ground.X, Ground.Y, LightZ },
		1000.f + Strength * 1000.f, 3 + static_cast<int>(std::lround(Strength * 3)) };
	BoltFlash(S, 0.08f, F);
	S.Radius *= 0.8f;
	--S.Exponent;
	Pending.push_back({ F.Time + Random(0.12f, 0.17f), Action::Flash, S, 0.06f });
	if (Random(0.f, 1.f) < 0.5f)
	{
		S.Radius *= 0.75f;
		Pending.push_back({ F.Time + Random(0.3f, 0.4f), Action::Flash, S, 0.05f });
	}
	const char* Sample = nullptr;
	if (Distance < 900) Sample = CloseThunder[std::uniform_int_distribution<int>(0, 3)(Rng)];
	else if (Distance < 2000) Sample = NearThunder[std::uniform_int_distribution<int>(0, 6)(Rng)];
	else Sample = FarThunder[std::uniform_int_distribution<int>(0, 5)(Rng)];
	Pending.push_back({ F.Time + Distance / 2200.f, Action::Thunder, {}, 0, Sample,
		Clamp(O.Volume, 0.f, 1.f) * (0.45f + 0.55f * Strength) });
}

void WeatherController::RunScheduled(const WeatherFrame& F)
{
	bool Flashed = false;
	for (std::size_t N = Pending.size(); N-- > 0;)
	{
		if (Pending[N].Time > F.Time) continue;
		const auto Event = Pending[N];
		Pending.erase(Pending.begin() + static_cast<std::ptrdiff_t>(N));
		if (Event.Kind == Action::Flash)
		{
			// Follow-up flashes reuse the light. The first strike owns the only bolt particle.
			if (!Flashed)
			{
				Fx.Flash(Event.Data.Light, Event.Data.Radius, Event.Data.Exponent, Event.Duration, F.GameTime);
				Flashed = true;
			}
		}
		else if (Event.Level > 0) { if (int Guid = Fx.Play(Event.Sample, Event.Level)) Thunder.push_back(Guid); }
	}
	if (F.Time < EffectCleanupAt) return;
	EffectCleanupAt = F.Time + 0.125;
	std::erase_if(Bolts, [&](WeatherEffect Effect) { return !Fx.Alive(Effect); });
	std::erase_if(Thunder, [&](int Guid) { return !Fx.Playing(Guid); });
}

void WeatherController::Update(const WeatherOptions& O, const WeatherFrame& F)
{
	if (!F.InGame || !F.World)
	{
		if (World) ForgetLevel();
		return;
	}
	if ((World && World != F.World) || (LastTime >= 0 && F.Time < LastTime)
		|| (LastGameTime >= 0 && F.GameTime + 1.f < LastGameTime)) ForgetLevel();
	World = F.World;
	LastTime = F.Time;
	LastGameTime = F.GameTime;
	RunScheduled(F);
	if (!F.Player || !O.Enabled || O.Type < 0 || O.Type > 2 || Clamp(O.Density, 0.f, 3.f) == 0)
	{
		if (Kind != -1)
		{
			ClearPrecipitation();
			Fx.AllowPrecipitation(false);
			RoofCheck = IdleRoofCheck = 0;
			ClearRoofSample = false;
		}
		StopLoops();
		NextStrike = 0;
		if (F.Player && O.LightningOnKill) PrepareLightning();
		return;
	}
	if (Kind != O.Type)
	{
		if (Kind == -1 && (!Fx.Ready() || !Fx.AllowPrecipitation(true))) return;
		ClearPrecipitation();
		Kind = O.Type;
	}
	bool CanStart = !UpdatePrecipitation(O, F);
	if (CanStart && !LightningPrepared && (O.Type == 2 || O.LightningOnKill))
	{
		PrepareLightning();
		CanStart = false;
	}
	if (O.Type != 2) NextStrike = 0;
	else if (NextStrike == 0) NextStrike = F.Time + 3;

	const bool StrikeDue = O.Type == 2 && CanStart && F.Time >= NextStrike;
	UpdateLoops(O.Type != 1, CanStart && !StrikeDue, O, F);
	if (!StrikeDue) return;
	const float Gap = 25.f - (std::clamp(O.LightningFrequency, 1, 10) - 1) * (22.f / 9.f);
	NextStrike = F.Time + Gap * Random(0.75f, 1.35f);
	const float Angle = Random(0, 2 * std::numbers::pi_v<float>);
	const float Distance = Random(300, 3000);
	Vector Ground = F.Camera + Vector{ std::cos(Angle) * Distance, std::sin(Angle) * Distance, -2048 };
	const Vector Top{ Ground.X, Ground.Y, F.Camera.Z + 1400 };
	Ground = Top + (Ground - Top) * std::clamp(Fx.Trace(Top, Ground, F.Player), 0.f, 1.f);
	StrikeAt(Ground, Top.Z, F.Camera.Z + 600, Distance, O, F);
}

void WeatherController::Kill(const WeatherOptions& O, const WeatherFrame& F, const Vector& Victim, int Index)
{
	if (!O.LightningOnKill || !F.InGame || !F.World || !F.Player || !Fx.Ready()) return;
	if (World && World != F.World) ForgetLevel();
	World = F.World;
	const Vector Start = Victim + Vector{ 0, 0, 72 };
	const Vector End = Victim + Vector{ 0, 0, 1400 };
	const float Fraction = std::clamp(Fx.Trace(Start, End, Index), 0.f, 1.f);
	const float Top = Start.Z + (End.Z - Start.Z) * Fraction - 8;
	StrikeAt(Victim, Top, Victim.Z + 160, std::sqrt((Victim - F.Camera).LengthSqr()), O, F);
}
