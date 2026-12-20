#include "CrashLog.h"

#include <Windows.h>
#include <ShlObj.h>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <mutex>
#include <string>

#include <MinHook/Include/MinHook.h>

namespace
{
	using ErrorFn = void(__cdecl*)(const char*, ...);
	using ExitFn = void(__cdecl*)(int);
	ErrorFn ErrorOriginal = nullptr;
	ExitFn ExitOriginal = nullptr;
	void* ErrorTarget = nullptr;
	void* ExitTarget = nullptr;
	void* VectoredHandle = nullptr;
	HMODULE Self = nullptr;
	std::mutex WriteLock;

	std::string LogPath()
	{
		std::string Path;
		PWSTR Documents = nullptr;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &Documents)))
		{
			char Buf[MAX_PATH]{};
			WideCharToMultiByte(CP_UTF8, 0, Documents, -1, Buf, MAX_PATH, nullptr, nullptr);
			Path = Buf;
		}
		CoTaskMemFree(Documents);
		Path += "\\CSGO From Scratch";
		CreateDirectoryA(Path.c_str(), nullptr);
		return Path + "\\crash.log";
	}

	// "client.dll+0x1234" for code addresses, empty for anything else
	std::string Describe(std::uintptr_t Address)
	{
		MEMORY_BASIC_INFORMATION Info{};
		if (!VirtualQuery(reinterpret_cast<void*>(Address), &Info, sizeof(Info))) return {};
		if (!(Info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return {};

		HMODULE Module = nullptr;
		if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(Address), &Module) || !Module)
			return {};

		char Name[MAX_PATH]{};
		GetModuleFileNameA(Module, Name, MAX_PATH);
		const char* Short = std::strrchr(Name, '\\');
		char Out[MAX_PATH + 32];
		std::snprintf(Out, sizeof(Out), "%s+0x%X", Short ? Short + 1 : Name, static_cast<unsigned>(Address - reinterpret_cast<std::uintptr_t>(Module)));
		return Out;
	}

	void Write(const std::string& Header, const void* StackFrom)
	{
		std::lock_guard Lock(WriteLock);

		std::string Text;
		char Time[64];
		const std::time_t Now = std::time(nullptr);
		std::tm Local{};
		localtime_s(&Local, &Now);
		std::strftime(Time, sizeof(Time), "%Y-%m-%d %H:%M:%S", &Local);
		Text += "==== "; Text += Time; Text += "  thread "; Text += std::to_string(GetCurrentThreadId()); Text += "\n";
		Text += Header + "\n";

		// walked call stack (frame pointers; may stop early in code built without them)
		void* Frames[48]{};
		const USHORT Count = RtlCaptureStackBackTrace(0, 48, Frames, nullptr);
		Text += "call stack:\n";
		for (USHORT I = 0; I < Count; ++I)
		{
			const std::string D = Describe(reinterpret_cast<std::uintptr_t>(Frames[I]));
			Text += "  " + (D.empty() ? "?" : D) + "\n";
		}

		// raw stack scan: every value that points into code, nearest first (catches what the walk misses)
		Text += "code addresses on the stack:\n";
		const auto* Tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
		auto P = reinterpret_cast<const std::uintptr_t*>(reinterpret_cast<std::uintptr_t>(StackFrom) & ~3u);
		const auto Top = reinterpret_cast<const std::uintptr_t*>(Tib->StackBase);
		int Found = 0;
		for (int Read = 0; P < Top && Read < 6000 && Found < 80; ++P, ++Read)
		{
			const std::string D = Describe(*P);
			if (D.empty()) continue;
			Text += "  " + D + "\n";
			++Found;
		}
		Text += "\n";

		if (FILE* F = nullptr; fopen_s(&F, LogPath().c_str(), "ab") == 0 && F)
		{
			std::fwrite(Text.data(), 1, Text.size(), F);
			std::fclose(F);
		}
		std::cout << "[CrashLog] " << Header << " (written to crash.log)\n";
	}

	void __cdecl ErrorHook(const char* Format, ...)
	{
		char Message[2048]{};
		va_list Args;
		va_start(Args, Format);
		std::vsnprintf(Message, sizeof(Message), Format ? Format : "", Args);
		va_end(Args);

		Write(std::string("tier0 Error(): ") + Message, &Format);
		ErrorOriginal("%s", Message);
	}

	void __cdecl ExitHook(int Code)
	{
		if (Code != 0)
			Write("Plat_ExitProcess(" + std::to_string(Code) + "): the game is exiting with an error (it crashes on purpose next)", &Code);
		ExitOriginal(Code);
	}

	// our own crashes: an access violation whose faulting instruction is in this DLL
	LONG CALLBACK Vectored(EXCEPTION_POINTERS* Info)
	{
		const auto* Rec = Info->ExceptionRecord;
		if (Rec->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;

		HMODULE Module = nullptr;
		if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(Rec->ExceptionAddress), &Module) || Module != Self)
			return EXCEPTION_CONTINUE_SEARCH;

		char Header[256];
		std::snprintf(Header, sizeof(Header), "access violation in the cheat at %s (%s 0x%08X)",
			Describe(reinterpret_cast<std::uintptr_t>(Rec->ExceptionAddress)).c_str(),
			Rec->ExceptionInformation[0] ? "writing" : "reading", static_cast<unsigned>(Rec->ExceptionInformation[1]));
		Write(Header, reinterpret_cast<void*>(static_cast<std::uintptr_t>(Info->ContextRecord->Esp)));
		return EXCEPTION_CONTINUE_SEARCH;
	}
}

namespace CrashLog
{
	void Install()
	{
		GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(&Install), &Self);

		if (HMODULE Tier0 = GetModuleHandleA("tier0.dll"))
		{
			ErrorTarget = reinterpret_cast<void*>(GetProcAddress(Tier0, "Error"));
			ExitTarget = reinterpret_cast<void*>(GetProcAddress(Tier0, "Plat_ExitProcess"));
		}

		if (ErrorTarget && MH_CreateHook(ErrorTarget, reinterpret_cast<void*>(&ErrorHook), reinterpret_cast<void**>(&ErrorOriginal)) == MH_OK)
			MH_EnableHook(ErrorTarget);
		if (ExitTarget && MH_CreateHook(ExitTarget, reinterpret_cast<void*>(&ExitHook), reinterpret_cast<void**>(&ExitOriginal)) == MH_OK)
			MH_EnableHook(ExitTarget);

		VectoredHandle = AddVectoredExceptionHandler(1, &Vectored);
		std::cout << "[CrashLog] " << (ErrorOriginal && ExitOriginal ? "on" : "partly on") << " -> " << LogPath() << "\n";
	}

	void Uninstall()
	{
		if (VectoredHandle) RemoveVectoredExceptionHandler(VectoredHandle);
		VectoredHandle = nullptr;
	}
}
