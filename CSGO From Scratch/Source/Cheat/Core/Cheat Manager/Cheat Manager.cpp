#include "Cheat Manager.h"

#include <cstdio>
#include <iostream>

#include <MinHook/Include/MinHook.h>
#include <Core/Interfaces/Interfaces.h>
#include <Core/Hooks/HookManager.h>
#include <Core/Hooks/Hooks/OverrideView.h>
#include <Core/NetVars/NetVars.h>
#include <Other/Events/Events.h>
#include <Volvo/Classes/CEntity.h>

#include <Features/Movement/Movement.h>
#include <Features/Aim/Aim.h>
#include <Features/Visuals/Visuals.h>
#include <Features/Misc/Misc.h>
#include <Features/Prediction/Prediction.h>
#include <Other/Keybinds/KeybindManager.h>
#include <Other/Menu/Menu.h>

CheatManager* GetCheatManager()
{
	static CheatManager GCheatManager{};
	return &GCheatManager;
}

bool CheatManager::OnInit()
{
	if (MH_Initialize() != MH_OK) return false;

	if (!AllocConsole()) return false;
	SetConsoleTitleA("Hi");
	FILE* Stream = nullptr;
	freopen_s(&Stream, "CONOUT$", "w", stdout);
	freopen_s(&Stream, "CONOUT$", "w", stderr);
	freopen_s(&Stream, "CONIN$", "r", stdin);

	if (!GetInterfaces()->Setup()) return false;
	std::cout << "[Interfaces] Success\n";
	if (!GetInterfaces()->Surface->SetupFont()) return false;
	std::cout << "[Surface] Success\n";
	GetNetVars()->Setup();
	std::cout << "[NetVars] Dumped " << std::dec << GetNetVars()->Data.size() << " NetVars\n";
	if (!GetHookManager()->OnInit()) return false;
	std::cout << "[Hooks] Success\n";
	if (!GetEvents()->OnInit()) return false;
	std::cout << "[Events] Success\n";

	return true;
}

void CheatManager::OnShutdown()
{
	GetInterfaces()->Input->CAM_ToFirstPerson();
	GetHookManager()->OnShutdown();
	GetEvents()->OnShutdown();

	fclose(stdin);
	fclose(stdout);
	fclose(stderr);
	FreeConsole();
}

void CheatManager::OnCMPrePrediction(CUserCmd* Cmd, CEntity* pLocal)
{
	if (pLocal->IsAlive())
	{
		GetMovement()->OnCMPrePrediction(Cmd);
	}
}

void CheatManager::OnCreateMove(CUserCmd* Cmd)
{
	CEntity* pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	if (pLocal->IsAlive())
	{
		this->OnCMPrePrediction(Cmd, pLocal);

		GetPrediction()->Start(Cmd);

		GetPrediction()->OnCreateMove(Cmd);
		GetAim()->OnCreateMove(Cmd);
		GetMisc()->OnCreateMove(Cmd);
		GetKeybindManager()->OnCreateMove();
		GetMovement()->OnCreateMove(Cmd);

		GetPrediction()->End();
	}

}

void CheatManager::OnPaintTraverse(int VGUIPannel)
{
	if (VGUIPannel == GetInterfaces()->EngineVGUI->GetPanel(PANEL_TOOLS))
	{
		GetVisuals()->OnPaintTraverse();
	}
}

void CheatManager::OnOverrideView(CViewSetup* ViewSetup)
{
	GetMisc()->OnOverrideView(ViewSetup);
}

void CheatManager::OnRender()
{
	GetMenu()->OnRender();
}
