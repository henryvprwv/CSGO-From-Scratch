#include "CreateMove.h"

#include <Core/Cheat Manager/Cheat Manager.h>
#include <Features/AntiAim/FakeLag.h>
#include <Features/Movement/FakeDuck.h>

// Called by the naked hook below. SendPacket is where the hook will read the new send flag.
extern "C" bool __cdecl CreateMoveDetour(void* This, float InputSampleTime, CUserCmd* Cmd, bool* SendPacket, bool OriginalSend)
{
	if (SendPacket)
		*SendPacket = OriginalSend;

	// the game's own ClientModeShared::CreateMove runs first (it can still change the command)
	const bool Result = CreateMoveOriginal(This, InputSampleTime, Cmd);

	if (!Cmd || !Cmd->CommandNumber)
		return Result;

	GetCheatManager()->OnCreateMove(Cmd);

	// last: fake lag needs the final command (buttons after aimbot / triggerbot).
	// Fake duck owns the send flag while it runs: its duck timing depends on the choke count.
	bool Send = GetFakeDuck()->IsActive() ? GetFakeDuck()->ShouldSend()
		: GetFakeLag()->OnCreateMove(Cmd, OriginalSend);

	// A packet carries at most 15 new commands (MAX_NEW_COMMANDS, CL_SendMove clamps to it): with 14
	// already held back this one has to go, or the oldest is dropped and never reaches the server.
	// The engine holds commands back too (cl_cmdrate, several ticks in one frame), so this also catches
	// fake lag running into one of those.
	if (!Send && GetFakeLag()->GetChokedCommands() >= FakeDuck::ChokeLimit)
		Send = true;

	GetFakeLag()->TrackSend(Send);
	GetFakeDuck()->OnSendDecided(Send);
	if (SendPacket)
		*SendPacket = Send;

	// false: the engine keeps its own view angles, so angle changes in Cmd stay silent
	return false;
}

// This build's CL_Move keeps bSendPacket in BL, and neither CHLClient::CreateMove nor
// CInput::CreateMove uses EBX, so CL_Move's BL is still live at this hook. Leave the rest
// of EBX alone (BH holds CL_Move's bFinalTick) and only replace BL after the detour.
__declspec(naked) bool __stdcall CreateMoveHook(float, CUserCmd*)
{
	__asm
	{
		push ebp
		mov ebp, esp
		sub esp, 4                  // local: new bSendPacket value

		movzx eax, bl               // engine's current bSendPacket
		mov byte ptr [ebp - 4], al

		push eax                    // bool OriginalSend
		lea eax, [ebp - 4]
		push eax                    // bool* SendPacket
		push dword ptr [ebp + 0Ch]  // CUserCmd* Cmd
		push dword ptr [ebp + 08h]  // float InputSampleTime
		push ecx                    // void* This (ClientModeShared*)
		call CreateMoveDetour
		add esp, 14h

		mov bl, byte ptr [ebp - 4]  // write the result back into CL_Move's BL
		mov esp, ebp
		pop ebp
		ret 8
	}
}