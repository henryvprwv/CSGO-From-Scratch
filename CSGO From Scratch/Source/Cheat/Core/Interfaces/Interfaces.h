#pragma once

#include <optional>

#include <Volvo/Interfaces/IClientEntityList.h>
#include <Volvo/Interfaces/IBaseClientDLL.h>
#include <Volvo/Interfaces/ClientModeShared.h>
#include <Volvo/Interfaces/IVEngineClient.h>
#include <Volvo/Interfaces/IEngineTrace.h>
#include <Volvo/Interfaces/ISurface.h>
#include <Volvo/Interfaces/IVDebugOverlay.h>
#include <Volvo/Interfaces/IPanel.h>
#include <Volvo/Interfaces/IEngineVGui.h>
#include <Volvo/Interfaces/ICvar.h>
#include <Volvo/Interfaces/IGameEvent.h>
#include <Volvo/Interfaces/CGlobalVarsBase.h>
#include <Volvo/Interfaces/IPrediction.h>
#include <Volvo/Interfaces/IMaterialSystem.h>
#include <Volvo/Interfaces/IVModelRender.h>
#include <Volvo/Interfaces/IVModelInfo.h>
#include <Volvo/Classes/WeaponInfo.h>

class Interfaces
{
public:
	bool Setup();
	std::optional<float> ReadCvarFloat(const char* Name) const;

	IClientEntityList* EntityList = nullptr;
	IBaseClientDLL* Client = nullptr;
	ClientModeShared* ClientModeS = nullptr;
	IVEngineClient* Engine = nullptr;
	IEngineTrace* Trace = nullptr;
	ISurface* Surface = nullptr;
	IVDebugOverlay* DebugOverlay = nullptr;
	IPanel* Panel = nullptr;
	IEngineVGui* EngineVGUI = nullptr;
	ICvar* ConVar = nullptr;
	IGameEventManager2* EventManager = nullptr;
	CGlobalVarsBase* GlobalVars = nullptr;
	class IInput* Input = nullptr;
	IPrediction* Prediction = nullptr;
	IGameMovement* GameMovement = nullptr;
	IMoveHelper* MoveHelper = nullptr;
	IVModelRender* ModelRender = nullptr;
	IMaterialSystem* MaterialSystem = nullptr;
	IVModelInfo* ModelInfo = nullptr;
	IPhysicsSurfaceProps* PhysicsProps = nullptr;
};

Interfaces* GetInterfaces();
