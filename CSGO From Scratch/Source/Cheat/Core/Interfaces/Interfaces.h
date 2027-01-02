#pragma once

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
#include <Volvo/Interfaces/IInput.h>
#include <Volvo/Interfaces/IViewRenderBeams.h>
#include <Volvo/Interfaces/CSGameMovement.h>
#include <Volvo/Interfaces/IPrediction.h>
#include <Volvo/Interfaces/IMoveHelper.h>

class Interfaces
{
public:
	bool Setup();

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
	IInput* Input = nullptr;
	IViewRenderBeams* Beams = nullptr;
	CSGameMovement* Movement = nullptr;
	IPrediction* Prediction = nullptr;
	IMoveHelper* MoveHelper = nullptr;
	void* SoundClient = nullptr;
	void* InputSystem = nullptr;
};

Interfaces* GetInterfaces();