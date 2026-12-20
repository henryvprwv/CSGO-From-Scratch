#pragma once

// When the game kills itself (tier0 Error() / Plat_ExitProcess with a non-zero code: it then writes to
// address 0 on purpose) or our own code crashes, write what happened to Documents\CSGO From Scratch\crash.log:
// the error text, and the code addresses on the stack as module+offset, so the cause can be found afterwards.
namespace CrashLog
{
	void Install();
	void Uninstall();
}
