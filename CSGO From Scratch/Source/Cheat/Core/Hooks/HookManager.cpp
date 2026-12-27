#include "HookManager.h"

#include <Core/Interfaces/Interfaces.h>
#include <Utility/Memory/Memory.h>

#include "Hooks/CreateMove.h"
#include "Hooks/PaintTraverse.h"
#include "Hooks/Render.h"
#include "Hooks/ModelRender.h"
#include "Hooks/FrameStageNotify.h"
#include "Hooks/View.h"
#include "Hooks/HudScope.h"
#include "Hooks/ClientModeUpdate.h"
#include "Hooks/CrashLog.h"
#include <Features/Skins/SkinChanger.h>
#include <Features/Visuals/Chams.h>
#include <Features/Visuals/WorldVisuals.h>
#include <Features/Visuals/Weather.h>
#include <Features/Visuals/Removals.h>
#include <Core/Menu/Menu.h>
#include <Windows.h>
#include <iostream>

HookManager* GetHookManager()
{
	static HookManager GHookManager{};
	return &GHookManager;
}

bool HookManager::OnInit()
{
    // shaderapidx9's global IDirect3DDevice9* (CShaderDeviceDx8::m_pD3DDevice)
    void* Device = nullptr;
    if (auto Address = GetMemory()->FindPattern("shaderapidx9.dll", "A1 ? ? ? ? 50 8B 08 FF 51 0C"))
        Device = **reinterpret_cast<void***>(Address + 1);

    std::cout << "[Hooks] D3D9 device " << (Device ? "Success" : "Failed") << "\n";
    if (!Device) return false;

    Hooks = {
        {"CreateMove", GetMemory()->Get(GetInterfaces()->ClientModeS, 24), reinterpret_cast<void*>(&CreateMoveHook), reinterpret_cast<void**>(&CreateMoveOriginal)},
        {"PaintTraverse", GetMemory()->Get(GetInterfaces()->Panel, 41), reinterpret_cast<void*>(&PaintTraverseHook), reinterpret_cast<void**>(&PaintTraverseOriginal)},
        {"Reset", GetMemory()->Get(Device, 16), reinterpret_cast<void*>(&ResetHook), reinterpret_cast<void**>(&ResetOriginal)},
        {"Present", GetMemory()->Get(Device, 17), reinterpret_cast<void*>(&PresentHook), reinterpret_cast<void**>(&PresentOriginal)},
        {"LockCursor", GetMemory()->Get(GetInterfaces()->Surface, 67), reinterpret_cast<void*>(&LockCursorHook), reinterpret_cast<void**>(&LockCursorOriginal)},
        {"DrawModelExecute", GetMemory()->Get(GetInterfaces()->ModelRender, 21), reinterpret_cast<void*>(&DrawModelExecuteHook), reinterpret_cast<void**>(&DrawModelExecuteOriginal)},
        {"FrameStageNotify", GetMemory()->Get(GetInterfaces()->Client, 37), reinterpret_cast<void*>(&FrameStageNotifyHook), reinterpret_cast<void**>(&FrameStageNotifyOriginal)},
        {"DoPostScreenSpaceEffects", GetMemory()->Get(GetInterfaces()->ClientModeS, 44), reinterpret_cast<void*>(&DoPostScreenEffectsHook), reinterpret_cast<void**>(&DoPostScreenEffectsOriginal)},
        {"FireEventClientSide", GetMemory()->Get(GetInterfaces()->EventManager, 9), reinterpret_cast<void*>(&FireEventClientSideHook), reinterpret_cast<void**>(&FireEventClientSideOriginal)},
        {"OverrideView", GetMemory()->Get(GetInterfaces()->ClientModeS, 18), reinterpret_cast<void*>(&OverrideViewHook), reinterpret_cast<void**>(&OverrideViewOriginal)},
        {"ClientModeUpdate", GetMemory()->Get(GetInterfaces()->ClientModeS, 48), reinterpret_cast<void*>(&ClientModeUpdateHook), reinterpret_cast<void**>(&ClientModeUpdateOriginal)}
    };

    for (auto& Hook : Hooks)
    {
        if (!Hook.Target) return false;

        MH_STATUS Result = MH_CreateHook(Hook.Target, Hook.Detour, Hook.Original);
        if (Result != MH_OK) return false;

        Result = MH_EnableHook(Hook.Target);
        if (Result != MH_OK) return false;

        std::cout << "[Hooks] " << Hook.Name << " Success!\n";
    }

    // optional: found by pattern, so a game update can't stop the rest from loading
    if (auto Paint = GetMemory()->FindPattern("client.dll", HudScopePaintPattern);
        Paint && MH_CreateHook(Paint, reinterpret_cast<void*>(&HudScopePaintHook), reinterpret_cast<void**>(&HudScopePaintOriginal)) == MH_OK
        && MH_EnableHook(Paint) == MH_OK)
        std::cout << "[Hooks] HudScopePaint Success!\n";
    else
        std::cout << "[Hooks] HudScopePaint not found (no scope overlay removal)\n";

    // fatal engine errors and our own crashes -> Documents\CSGO From Scratch\crash.log
    CrashLog::Install();

    return true;
}

void HookManager::OnShutdown()
{
	CrashLog::Uninstall();
	MH_DisableHook(MH_ALL_HOOKS);

	// give the game back as it was: world materials, hidden smoke / scope, then every skin
	GetChams()->RestoreOcclusion();
	GetWorldVisuals()->Shutdown();
	GetWeather()->Shutdown();
	GetRemovals()->Shutdown();
	GetSkinChanger()->Shutdown();

	// let a Present that is still running on the render thread finish before ImGui goes away
	Sleep(100);
	GetMenu()->Shutdown();

	MH_RemoveHook(MH_ALL_HOOKS);
	MH_Uninitialize();
}
