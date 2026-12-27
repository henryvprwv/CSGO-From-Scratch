#include "Weather.h"
#include "WeatherController.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cmath>
#include <cstring>

#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Hooks/Hooks/FrameStageNotify.h>
#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CViewSetup.h>

namespace
{
	struct Runtime
	{
		WeatherController Controller{ GetEngineWeatherEffects(), static_cast<unsigned>(GetTickCount64()) };
		Vector Camera{};
		float Yaw = 0;
		int ViewFrame = -1;
	};
	Runtime& State() { static Runtime Value; return Value; }
	WeatherOptions Options()
	{
		const auto& O = GetConfig()->Weather;
		return { Keybinds::IsOn(O), O.Type, O.Density, O.LightningFrequency, O.LightningOnKill, O.Volume };
	}
	WeatherFrame Frame()
	{
		auto I = GetInterfaces();
		WeatherFrame F;
		F.InGame = I->Engine->IsInGame();
		F.Time = GetTickCount64() / 1000.0;
		F.Delta = I->GlobalVars->AbsFrameTime;
		F.GameTime = I->GlobalVars->CurrentTime;
		if (!F.InGame) return F;
		F.World = reinterpret_cast<std::uintptr_t>(I->EntityList->GetClientEntity(0));
		F.Player = I->Engine->GetLocalPlayer();
		auto Local = CEntity::GetLocalPlayer();
		if (!Local) { F.Player = 0; return F; }
		if (State().ViewFrame == I->GlobalVars->FrameCount)
		{
			F.Camera = State().Camera;
			F.Yaw = State().Yaw;
		}
		else
		{
			F.Camera = Local->GetEyePosition();
			F.Yaw = I->Engine->GetViewAngles().Y;
		}
		return F;
	}
}

Weather* GetWeather() { static Weather Value; return &Value; }

void Weather::OnView(const CViewSetup* View)
{
	if (!View || !std::isfinite(View->origin.X) || !std::isfinite(View->origin.Y)
		|| !std::isfinite(View->origin.Z) || !std::isfinite(View->angles.Y)) return;
	State().Camera = View->origin;
	State().Yaw = View->angles.Y;
	State().ViewFrame = GetInterfaces()->GlobalVars->FrameCount;
}

void Weather::OnFrameStage(int Stage)
{
	if (Stage == FRAME_RENDER_START) State().Controller.Update(Options(), Frame());
}

void Weather::OnEvent(IGameEvent* Event)
{
	if (!Event) return;
	if (std::strcmp(Event->GetName(), "cs_game_disconnected") == 0)
	{
		State().Controller.ForgetLevel();
		State().ViewFrame = -1;
		return;
	}
	if (std::strcmp(Event->GetName(), "player_death") != 0 || !GetConfig()->Weather.LightningOnKill) return;
	auto I = GetInterfaces();
	if (!I->Engine->IsInGame()) return;
	const int Player = I->Engine->GetLocalPlayer();
	const int Attacker = I->Engine->GetPlayerForUserID(Event->GetInt("attacker"));
	const int Victim = I->Engine->GetPlayerForUserID(Event->GetInt("userid"));
	if (Attacker != Player || Victim == Player || Victim <= 0) return;
	auto Local = I->EntityList->GetClientEntity(Player);
	auto Target = I->EntityList->GetClientEntity(Victim);
	if (!Local || !Target || Target->GetTeam() < 2 || Target->GetTeam() == Local->GetTeam()) return;
	State().Controller.Kill(Options(), Frame(), Target->GetNetworkOrigin(), Victim);
}

void Weather::Shutdown() { State().Controller.Shutdown(); State().ViewFrame = -1; }
