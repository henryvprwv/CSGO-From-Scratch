#include "Interfaces.h"

#include <Volvo/Interfaces/IInput.h>
#include <Utility/Memory/Memory.h>

#include <Windows.h>
#include <iostream>

Interfaces* GetInterfaces()
{
	static Interfaces GInterfaces{};
	return &GInterfaces;
}

std::optional<float> Interfaces::ReadCvarFloat(const char* Name) const
{
	if (!ConVar) return std::nullopt;
	// Legacy ICvar::FindVar and ConVar::GetFloat, also used by grenade prediction.
	const auto Var = GetMemory()->Call<void*>(ConVar, 15, Name);
	if (!Var) return std::nullopt;
	return GetMemory()->Call<float>(Var, 12);
}

//https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/public/tier1/interface.h#L62-L68

template <typename T>
T* GetInterface(const char* InterfaceName, const char* ModuleName)
{
	const auto Handle = GetModuleHandleA(ModuleName);

	if (!Handle) return nullptr;

	const auto FunctionAddress = GetProcAddress(Handle, "CreateInterface");

	if (!FunctionAddress) return nullptr;

	using CreateInterfaceFn = T* (*)(const char*, int*);
	const auto CreateInterface = reinterpret_cast<CreateInterfaceFn>(FunctionAddress);

	auto Result = CreateInterface(InterfaceName, nullptr);

	if (Result)
		std::cout << "[Interfaces] " << InterfaceName << " Success @ " << std::hex << Result << "\n";
	else 
		std::cout << "[Interfaces] " << InterfaceName << " Failed\n";

	return Result;
}

bool Interfaces::Setup()
{
	EntityList = GetInterface<IClientEntityList>("VClientEntityList003", "client.dll");
	if (!EntityList) return false;

	Client = GetInterface<IBaseClientDLL>("VClient018", "client.dll");
	if (!Client) return false;

	/*
	https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/game/client/cdll_client_int.cpp#L627
	https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/game/client/cdll_client_int.cpp#L1285-L1288

	.text:10260730                   HudProcessInput proc near               ; DATA XREF: .rdata:10BBF94C↓o
	.text:10260730 55                                push    ebp
	.text:10260731 8B EC                             mov     ebp, esp
	.text:10260733 8B 0D 70 11 2C 15                 mov     ecx, dword_152C1170 // 5 bytes are before the 4 byte ptr
	.text:10260739 8B 01                             mov     eax, [ecx]
	.text:1026073B 5D                                pop     ebp
	.text:1026073C FF 60 30                          jmp     dword ptr [eax+30h]
	.text:1026073C                   HudProcessInput endp
	*/																							
	//																^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
	//															    10th index in the CHLClient interface + 5 bytes into that fn is our ClientModeShared ptr
	ClientModeS = **reinterpret_cast<ClientModeShared***>((*reinterpret_cast<unsigned int**>(Client))[10] + 5);
	if (!ClientModeS) return false;

	Engine = GetInterface<IVEngineClient>("VEngineClient014", "engine.dll");
	if (!Engine) return false;

	Trace = GetInterface<IEngineTrace>("EngineTraceClient004", "engine.dll");
	if (!Trace) return false;

	Surface = GetInterface<ISurface>("VGUI_Surface031", "vguimatsurface.dll");
	if (!Surface) return false;

	DebugOverlay = GetInterface<IVDebugOverlay>("VDebugOverlay004", "engine.dll");
	if (!DebugOverlay) return false;

	Panel = GetInterface<IPanel>("VGUI_Panel009", "vgui2.dll");
	if (!Panel) return false;

	EngineVGUI = GetInterface<IEngineVGui>("VEngineVGui001", "engine.dll");
	if (!EngineVGUI) return false;

	ConVar = GetInterface<ICvar>("VEngineCvar007", "vstdlib.dll");
	if (!ConVar) return false;

	EventManager = GetInterface<IGameEventManager2>("GAMEEVENTSMANAGER002", "engine.dll");
	if (!EventManager) return false;

	GlobalVars = **reinterpret_cast<CGlobalVarsBase***>((*reinterpret_cast<uintptr_t**>(Client))[11] + 10);
	if (!GlobalVars) return false;

	// CHLClient::IN_ActivateMouse (16) starts with mov ecx, offset g_Input (B9 imm32): the immediate
	// IS the CInput object's address, so one dereference. (Two read the object's vtable pointer.)
	Input = *reinterpret_cast<IInput**>((*reinterpret_cast<uintptr_t**>(Client))[16] + 1);
	std::cout << "[Interfaces] Input " << (Input ? "Success" : "Failed") << "\n";
	if (!Input) return false;

	Prediction = GetInterface<IPrediction>("VClientPrediction001", "client.dll");
	if (!Prediction) return false;

	ModelRender = GetInterface<IVModelRender>("VEngineModel016", "engine.dll");
	if (!ModelRender) return false;

	MaterialSystem = GetInterface<IMaterialSystem>("VMaterialSystem080", "materialsystem.dll");
	if (!MaterialSystem) return false;

	ModelInfo = GetInterface<IVModelInfo>("VModelInfoClient004", "engine.dll");
	if (!ModelInfo) return false;

	// surface materials for bullet penetration (autowall)
	PhysicsProps = GetInterface<IPhysicsSurfaceProps>("VPhysicsSurfaceProps001", "vphysics.dll");
	if (!PhysicsProps) return false;

	GameMovement = GetInterface<IGameMovement>("GameMovement001", "client.dll");
	if (!GameMovement) return false;

	// mov ecx, g_pMoveHelper (not exported, so it's found by pattern)
	if (auto Address = GetMemory()->FindPattern("client.dll", "8B 0D ? ? ? ? 8B 46 08 68"))
		MoveHelper = **reinterpret_cast<IMoveHelper***>(Address + 2);

	std::cout << "[Interfaces] MoveHelper " << (MoveHelper ? "Success" : "Failed") << "\n";
	if (!MoveHelper) return false;

	/*
	https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/game/client/cdll_client_int.cpp#L628
	https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/game/client/cdll_client_int.cpp#L1294-L1296
	.text:10260740                                                 HudUpdate       proc near               ; DATA XREF: .rdata:10BBF950↓o [Index 11 of CHLClient]
	.text:10260740
	.text:10260740                                                 var_48          = dword ptr -48h
	.text:10260740                                                 var_C           = dword ptr -0Ch
	.text:10260740                                                 var_8           = dword ptr -8
	.text:10260740                                                 var_4           = dword ptr -4
	.text:10260740                                                 arg_0           = byte ptr  8
	.text:10260740
	.text:10260740 55                                                              push    ebp
	.text:10260741 8B EC                                                           mov     ebp, esp
	.text:10260743 83 E4 C0                                                        and     esp, 0FFFFFFC0h
	.text:10260746 83 EC 3C                                                        sub     esp, 3Ch
	.text:10260749 A1 E0 F8 DA 10                                                  mov     eax, off_10DAF8E0 // 10 bytes are infront of our 4 byte pointer this time
	*/

	return true;
}
