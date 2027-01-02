#include "HookManager.h"

#include <Core/Interfaces/Interfaces.h>
#include <Utility/Memory/Memory.h>

#include "Hooks/CreateMove.h"
#include "Hooks/PaintTraverse.h"
#include "Hooks/OverrideView.h"
#include "Hooks/CalcViewModelView.h"
#include "Hooks/EmitSound.h"
#include <iostream>

HookManager* GetHookManager()
{
	static HookManager GHookManager{};
	return &GHookManager;
}

bool HookManager::OnInit()
{
    Hooks = {
        {"CreateMove", GetMemory()->Get(GetInterfaces()->ClientModeS, 24), reinterpret_cast<LPVOID>(&CreateMoveHook), reinterpret_cast<LPVOID*>(&CreateMoveOriginal)},
        {"OverrideView", GetMemory()->Get(GetInterfaces()->ClientModeS, 18), reinterpret_cast<LPVOID>(&OverrideViewHook), reinterpret_cast<LPVOID*>(&OverrideViewOriginal)},
        {"PaintTraverse", GetMemory()->Get(GetInterfaces()->Panel, 41), reinterpret_cast<LPVOID>(&PaintTraverseHook), reinterpret_cast<LPVOID*>(&PaintTraverseOriginal)},
        {"CalcViewModelView",reinterpret_cast<LPVOID>(GetMemory()->FindPattern("client.dll", "55 8B EC 83 EC ? 56 57 8B 7D ? 8B F1 85 FF 0F 84 ? ? ? ? ? ? 8B CF")), reinterpret_cast<LPVOID>(&CalcVMVHook), reinterpret_cast<LPVOID*>(&CalcVMVOriginal)},
        {"EmitSound", reinterpret_cast<LPVOID>(GetMemory()->Get(GetInterfaces()->SoundClient, 5)), reinterpret_cast<LPVOID>(&EmitSoundHook), reinterpret_cast<LPVOID*>(&EmitSoundOriginal)}
    };

    for (HookData& Hook : Hooks)
    {
        if (!Hook.Target) return false;

        MH_STATUS Result = MH_CreateHook(Hook.Target, Hook.Detour, Hook.Original);
        if (Result != MH_OK) return false;

        Result = MH_EnableHook(Hook.Target);
        if (Result != MH_OK) return false;

        std::cout << "[Hooks] " << Hook.Name << " Success!\n";
    }
    return true;
}

void HookManager::OnShutdown()
{
	MH_DisableHook(MH_ALL_HOOKS);
	MH_RemoveHook(MH_ALL_HOOKS);
	MH_Uninitialize();
}