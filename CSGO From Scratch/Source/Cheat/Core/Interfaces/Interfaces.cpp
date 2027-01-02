#include "Interfaces.h"

#include <Windows.h>
#include <iostream>

Interfaces* GetInterfaces()
{
	static Interfaces GInterfaces{};
	return &GInterfaces;
}

template <typename T>
void PrintSuccess(const char* InterfaceName, T Address)
{
	std::cout << "[Interfaces] " << InterfaceName << " Success @ " << std::hex << Address << "\n";
}

//https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/public/tier1/interface.h#L62-L68

template <typename T>
T* GetInterface(const char* InterfaceName, const char* ModuleName)
{
	const HMODULE Handle = GetModuleHandleA(ModuleName);

	if (!Handle) return nullptr;

	const FARPROC FunctionAddress = GetProcAddress(Handle, "CreateInterface");

	if (!FunctionAddress) return nullptr;

	using CreateInterfaceFn = T* (*)(const char*, int*);
	const CreateInterfaceFn CreateInterface = reinterpret_cast<CreateInterfaceFn>(FunctionAddress);

	T* Result = CreateInterface(InterfaceName, nullptr);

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

	PrintSuccess<ClientModeShared*>("ClientModeS", ClientModeS);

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

	PrintSuccess<CGlobalVarsBase*>("GlobalVars", GlobalVars);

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

	Input = *reinterpret_cast<IInput**>((*reinterpret_cast<uintptr_t**>(Client))[16] + 1);
	if (!Input) return false;

	PrintSuccess<IInput*>("Input", Input);

	/*
	https://github.com/ValveSoftware/source-sdk-2013/blob/20709ee115380dea9bdab5da70243262d25ae1dd/src/game/client/cdll_client_int.cpp#L1377-L1380
	.text:10260A60                IN_ActivateMouse proc near              ; DATA XREF: .rdata:10BBF964↓o
	.text:10260A60 A1 B0 27 26 15                 mov     eax, dword_152627B0
	.text:10260A65 B9 B0 27 26 15                 mov     ecx, offset dword_152627B0
	.text:10260A6A FF 60 5C                       jmp     dword ptr [eax+5Ch]
	.text:10260A6A                IN_ActivateMouse endp
	*/

	Beams = *reinterpret_cast<IViewRenderBeams**>((*reinterpret_cast<uintptr_t**>(Client))[7] + 0x14F);

	PrintSuccess<IViewRenderBeams*>("Beams", Beams);

	/*
	https://github.com/ValveSoftware/source-sdk-2013/blob/93cc9fd08e7fcf31c91429bedf205f4d369eadea/src/game/client/cdll_client_int.cpp#L1756

	.text:102618F0                   LevelShutdown   proc near               ; DATA XREF: .rdata:10BBF940↓o
	.text:102618F0
	.text:102618F0                   var_30          = dword ptr -30h
	.text:102618F0                   var_2C          = byte ptr -2Ch
	.text:102618F0
	.text:102618F0 55                                push    ebp

	-> 102618F0 start of LevelShutdown

	.text:10261A2E                   loc_10261A2E:                           ; CODE XREF: LevelShutdown+12F↑j
	.text:10261A2E E8 2D 12 09 00                    call    sub_102F2C60
	.text:10261A33 8B 0D 50 49 34 15                 mov     ecx, dword_15344950
	.text:10261A39 8B 01                             mov     eax, [ecx]
	.text:10261A3B FF 50 08                          call    dword ptr [eax+8]
	.text:10261A3E A1 A0 98 DF 10                    mov     eax, off_10DF98A0 -> is beams
	
	.data:10DF98A0 FC FE BE 10    off_10DF98A0     dd offset ??_7CViewRenderBeams@@6B@ 

	dd -> 4 bytes -> we need to add 1 to 10261A3E to skip A1
	10261A3E + 1 = 10261A3F

	now calculate the offset from LevelShutdown like so: 10261A3F - 102618F0 = 14F
	
	------>>>>>> 0x14F is the offset
	holy this this is complicated (probably cuz i chose the worst way to get the addr of beams xd)
	*/

	Movement = GetInterface<CSGameMovement>("GameMovement001", "client.dll");
	if (!Movement) return false;

	Prediction = GetInterface<IPrediction>("VClientPrediction001", "client.dll");
	if (!Prediction) return false;

	uintptr_t PlayStepSoundAddress = GetMemory()->FindPattern("client.dll", "55 8B EC 8B 45 ? 81 EC ? ? ? ? 53 8B D9 56 57 85 C0");

	const std::uint32_t MHPointer = *reinterpret_cast<const std::uint32_t*>(PlayStepSoundAddress + 0x173);

	MoveHelper = *reinterpret_cast<IMoveHelper**>(static_cast<std::uintptr_t>(MHPointer));
	if (!MoveHelper) return false;

	/*
	https://github.com/ValveSoftware/source-sdk-2013/blob/93cc9fd08e7fcf31c91429bedf205f4d369eadea/src/game/shared/baseplayer_shared.cpp#L699

	101B2F60 start of PlayStepSound
	101B30D1 8B 0D C0 4C 33 15  mov ecx, MOVEHELPER_POINTER
	add 2 to 101B30D1
	-> movehelper is at 101B30D3

	offset is 101B30D3 - 101B2F60 = 173
	*/

	SoundClient = GetInterface<void>("IEngineSoundClient003", "engine.dll");
	if (!SoundClient) return false;

	InputSystem = GetInterface<void>("InputSystemVersion001", "inputsystem.dll");
	if (!InputSystem) return false;

	return true;
}
