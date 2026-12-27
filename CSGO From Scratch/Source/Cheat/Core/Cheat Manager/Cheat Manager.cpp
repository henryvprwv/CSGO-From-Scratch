#include <Features/Aim/ShotLog.h>
#include "Cheat Manager.h"

#include <cstdio>
#include <iostream>

#include <MinHook/Include/MinHook.h>
#include <Core/Interfaces/Interfaces.h>
#include <Core/Hooks/HookManager.h>
#include <Core/NetVars/NetVars.h>
#include <Other/Events/Events.h>
#include <Core/Prediction/EnginePrediction.h>
#include <Volvo/Classes/CEntity.h>

#include <Features/Movement/Movement.h>
#include <Features/Movement/FakeDuck.h>
#include <Features/Movement/QuickPeek.h>
#include <Features/Aim/Aim.h>
#include <Features/Aim/Backtrack.h>
#include <Features/Aim/Ragebot.h>
#include <Features/Misc/AutoDefuse.h>
#include <Features/AntiAim/AntiAim.h>
#include <Features/Visuals/Removals.h>
#include <Features/Visuals/Visuals.h>
#include <Features/Misc/Misc.h>
#include <Features/Nade Prediction/NadePred.h>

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
	GetHookManager()->OnShutdown();
	GetEvents()->OnShutdown();

	fclose(stdin);
	fclose(stdout);
	fclose(stderr);
	FreeConsole();
}

void CheatManager::OnCreateMove(CUserCmd* Cmd)
{
	auto pLocal = CEntity::GetLocalPlayer();

	if (pLocal && pLocal->IsAlive())
	{
		GetBacktrack()->Update();

		GetMovement()->OnCreateMove(Cmd);
		// after Movement: they replace the player's duck / movement keys
		GetFakeDuck()->OnCreateMove(Cmd);
		GetQuickPeek()->OnCreateMove(Cmd);
		GetAim()->OnCreateMove(Cmd);

		// after Aim, so it sees the trigger bot's IN_ATTACK
		GetBacktrack()->OnCreateMove(Cmd);

		// Braking replaces this command's movement, so it needs the velocity before that movement.
		const Vector InitialVelocity = pLocal->GetVelocity();
		const bool StartedOnGround = (pLocal->GetFlags() & FL_ONGROUND) != 0;
		GetEnginePrediction()->Start(Cmd);
		// needs the predicted eye position / velocity / tick base
		GetRagebot()->OnCreateMove(Cmd, InitialVelocity, StartedOnGround);
		// fake duck: shots only leave from standing height (trigger bot's and ragebot's alike)
		GetFakeDuck()->FilterAttack(Cmd);
		// miss log: the ragebot's shot counts only if IN_ATTACK is still there
		GetShotLog()->Commit((Cmd->Buttons & IN_ATTACK) != 0);
		// after both aimbots: walks back once this command fires
		GetQuickPeek()->AfterAim(Cmd);
		GetNadePred()->OnCreateMove(Cmd);
		// after the aimbots (it decides about their shot), before anti-aim (which skips IN_USE commands)
		GetAutoDefuse()->OnCreateMove(Cmd);
		// last: leaves the angles alone on ticks that shoot / throw, so it needs the final buttons
		GetAntiAim()->OnCreateMove(Cmd);
		GetEnginePrediction()->End();

		// these are the angles the server ends up with (fake lag only delays when it gets them)
		GetAntiAim()->StoreSentAngles(Cmd->ViewAngles);
	}
	else
	{
		GetNadePred()->Clear();
		GetBacktrack()->Clear();
		GetFakeDuck()->Reset();
		GetQuickPeek()->Reset();
		GetAntiAim()->ClearSentAngles();
	}
}

void CheatManager::OnPaintTraverse(int VGUIPannel)
{
	if (VGUIPannel == GetInterfaces()->EngineVGUI->GetPanel(PANEL_TOOLS))
	{
		GetVisuals()->OnPaintTraverse();
		GetRemovals()->DrawScopeLines();
		GetMisc()->DrawHitMarkers();
		GetNadePred()->OnPaintTraverse();
		GetBacktrack()->OnPaintTraverse();
		GetQuickPeek()->OnPaintTraverse();
		GetShotLog()->Update();
		GetRagebot()->OnPaintTraverse();
	}
}
