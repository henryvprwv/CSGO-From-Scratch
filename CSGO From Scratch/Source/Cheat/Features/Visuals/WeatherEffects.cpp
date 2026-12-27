// Native backend ported from the user-supplied "Weather by Onii" Weather.lua.
#include "WeatherEffects.h"
#include "WeatherParticleBridge.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

#include <Core/Interfaces/Interfaces.h>
#include <Utility/Memory/Memory.h>

namespace
{
	bool Accessible(std::uintptr_t Address, std::size_t Bytes, bool Write = false)
	{
		if (!Address || Bytes > std::numeric_limits<std::uintptr_t>::max() - Address) return false;
		const auto End = Address + Bytes;
		while (Address < End)
		{
			MEMORY_BASIC_INFORMATION Info{};
			if (!VirtualQuery(reinterpret_cast<void*>(Address), &Info, sizeof(Info)) || Info.State != MEM_COMMIT
				|| (Info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
			const DWORD Protection = Info.Protect & 0xFF;
			if (Write && Protection != PAGE_READWRITE && Protection != PAGE_WRITECOPY
				&& Protection != PAGE_EXECUTE_READWRITE && Protection != PAGE_EXECUTE_WRITECOPY) return false;
			const std::uintptr_t Next = reinterpret_cast<std::uintptr_t>(Info.BaseAddress) + static_cast<std::uintptr_t>(Info.RegionSize);
			if (Next <= Address) return false;
			Address = std::min<std::uintptr_t>(End, Next);
		}
		return true;
	}
	template <class T> T Read(std::uintptr_t Address)
	{
		T Value{};
		if (Accessible(Address, sizeof(T))) std::memcpy(&Value, reinterpret_cast<void*>(Address), sizeof(T));
		return Value;
	}
	template <class T> bool Write(std::uintptr_t Address, const T& Value)
	{
		if (!Accessible(Address, sizeof(T), true)) return false;
		std::memcpy(reinterpret_cast<void*>(Address), &Value, sizeof(T));
		return true;
	}
	bool Bytes(std::uintptr_t Address, std::initializer_list<unsigned char> Expected)
	{
		return Accessible(Address, Expected.size())
			&& std::equal(Expected.begin(), Expected.end(), reinterpret_cast<unsigned char*>(Address));
	}
	std::uintptr_t CallTarget(std::uintptr_t Address)
	{
		return Bytes(Address, { 0xE8 }) ? Address + 5 + Read<std::int32_t>(Address + 1) : 0;
	}
	std::uintptr_t Virtual(void* Instance, int Index)
	{
		return Read<std::uintptr_t>(Read<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(Instance)) + Index * 4);
	}
	void* Interface(const char* Module, const char* Name)
	{
		auto Handle = GetModuleHandleA(Module);
		if (!Handle) return nullptr;
		using Factory = void*(__cdecl*)(const char*, int*);
		auto Create = reinterpret_cast<Factory>(GetProcAddress(Handle, "CreateInterface"));
		return Create ? Create(Name, nullptr) : nullptr;
	}

	// Five / six stack parameters, exactly as the Lua script's ret 14h / ret 18h
	// initializer replacements. These compiled methods need no engine-code gadgets.
	void __fastcall QuietScalar(void*, void*, void*, void*, void*, void*, void*) {}
	void __fastcall QuietBlock(void*, void*, void*, void*, void*, void*, void*, void*) {}
	constexpr const char* Culled[] = { "rain", "snow", "snow_outer", "rain_storm", "rain_storm_outer" };
	constexpr const char* Lightning[] = {
		"storm_lightning_01", "storm_lightning_01_thin", "storm_lightning_01_branch_01", "storm_lightning_01_branch_02",
		"storm_lightning_01_branch_03", "storm_lightning_01_glow", "storm_lightning_01_modglow", "storm_lightning_01_cloud"
	};
	struct DynamicLight
	{
		int Flags;
		Vector Origin;
		float Radius;
		unsigned char R, G, B;
		signed char Exponent;
		float Die, Decay, Minlight;
		int Key;
	};
	static_assert(sizeof(DynamicLight) == 40 && offsetof(DynamicLight, Die) == 24);

	class EngineWeatherEffects final : public IWeatherEffects
	{
		using FindIndex = void(__thiscall*)(void*, std::uint16_t*, const char*);
		using Precache = void(__thiscall*)(void*);
		using SetPoint = void(__thiscall*)(void*, int, const Vector*);
		using StopEmission = void(__thiscall*)(void*, int, int, int, int);
		struct RadiusEdit { const char* Name; int Index; std::uintptr_t Initializer; float Min, Max; };
		bool Searched = false, Available = false, CullWarning = false;
		void* Create = nullptr;
		std::uintptr_t Dictionary = 0, CullVtable = 0, RadiusVtable = 0;
		FindIndex Find = nullptr;
		Precache Cache = nullptr;
		SetPoint Set = nullptr;
		StopEmission StopFn = nullptr;
		std::array<std::uintptr_t, 38> Quiet{}; // RTTI locator + 37 virtual methods
		bool CullChanged = false;
		std::vector<RadiusEdit> RadiusEdits;
		void* Sound = nullptr;
		void* Lights = nullptr;
		DynamicLight* LastLight = nullptr;
		std::unordered_set<std::string> CachedSounds;
		std::unordered_set<std::string> MissingSounds;
		std::unordered_set<std::string> MissingDefinitions;

		std::uintptr_t Definition(const char* Name, bool PrecacheIt = true)
		{
			const auto Dict = Read<std::uintptr_t>(Dictionary);
			if (!Dict || !Find) return 0;
			std::uint16_t Index = 0xFFFF;
			if (!Accessible(Dict, 0x20)) return 0;
			Find(reinterpret_cast<void*>(Dict + 0x14), &Index, Name);
			const int Count = Read<int>(Dict + 0xC);
			if (Index == 0xFFFF || Count <= 0 || Count > 65535 || Index >= Count) return 0;
			const auto Value = Read<std::uintptr_t>(Read<std::uintptr_t>(Dict) + Index * 4);
			if (!Accessible(Value, 0x260)) return 0;
			if (PrecacheIt) Cache(reinterpret_cast<void*>(Value));
			return Value;
		}
		std::uintptr_t Initializer(const char* Name, int Index)
		{
			const auto Def = Definition(Name, false);
			if (!Def) return 0;
			const auto List = Def + 0x16C;
			const int Count = Read<int>(List + 0xC);
			if (Count <= 0 || Count > 64 || Index < 0 || Index >= Count) return 0;
			return Read<std::uintptr_t>(Read<std::uintptr_t>(List) + Index * 4);
		}
		template <class Fn> void EachInitializer(std::uintptr_t Def, std::uintptr_t Vtable, Fn&& Visit)
		{
			if (!Def) return;
			const int Count = Read<int>(Def + 0x16C + 0xC);
			const auto Elements = Read<std::uintptr_t>(Def + 0x16C);
			if (!Elements || Count <= 0 || Count > 64) return;
			for (int N = 0; N < Count; ++N)
			{
				const auto Operator = Read<std::uintptr_t>(Elements + N * 4);
				if (Operator && Read<std::uintptr_t>(Operator) == Vtable) Visit(Operator, N);
			}
		}
		void PrepareCull(const char* Name, std::uintptr_t Def)
		{
			if (!CullVtable || !std::ranges::any_of(Culled, [&](const char* System) { return std::strcmp(System, Name) == 0; }))
				return;

			// Prepare only the definition being created, including when a later spawn
			// resolves a reloaded definition. Live emitters need no periodic rescans.
			const auto QuietVtable = reinterpret_cast<std::uintptr_t>(Quiet.data() + 1);
			EachInitializer(Def, CullVtable, [&](std::uintptr_t Operator, int)
			{
				if (Write(Operator, QuietVtable)) CullChanged = true;
			});
		}
		void RestoreRadius()
		{
			for (const auto& Edit : RadiusEdits)
				if (Initializer(Edit.Name, Edit.Index) == Edit.Initializer
					&& Read<std::uintptr_t>(Edit.Initializer) == RadiusVtable)
				{
					Write(Edit.Initializer + 0x5C, Edit.Min);
					Write(Edit.Initializer + 0x60, Edit.Max);
				}
			RadiusEdits.clear();
		}
		void FindOptionalInterfaces()
		{
			Lights = Interface("engine.dll", "VEngineEffects001");
			const auto Alloc = Virtual(Lights, 4);
			if (!Bytes(Alloc, { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0xE8 })
				|| !Bytes(Alloc + 11, { 0x5D, 0xC2, 0x04, 0 })
				|| !Bytes(CallTarget(Alloc + 6), { 0x53, 0x56, 0x8B, 0xD9, 0xBA, 0x20, 0, 0, 0 }))
			{
				Lights = nullptr;
				std::puts("[KING] Weather: dynamic lightning light is unavailable for this engine build.");
			}
			Sound = Interface("engine.dll", "IEngineSoundClient003");
			if (!Bytes(Virtual(Sound, 0), { 0x55, 0x8B, 0xEC, 0xA1 })
				|| !Bytes(Virtual(Sound, 12), { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x68, 0xF3, 0x0F, 0x10, 0x4D, 0x18 })
				|| !Bytes(Virtual(Sound, 15), { 0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0xE8 })
				|| !Bytes(Virtual(Sound, 16), { 0x55, 0x8B, 0xEC, 0x8A, 0x55, 0x0C, 0x8B, 0x4D, 0x08, 0xE8 })
				|| !Bytes(Virtual(Sound, 17), { 0x55, 0x8B, 0xEC, 0xF3, 0x0F, 0x10, 0x4D, 0x0C, 0x8B, 0x4D, 0x08, 0xE8 }))
			{
				Sound = nullptr;
				std::puts("[KING] Weather: native rain/thunder audio is unavailable for this engine build.");
			}
		}

	public:
		bool Ready() override
		{
			if (Searched) return Available;
			Searched = true;
			const char* ModuleName = GetModuleHandleA("client.dll") ? "client.dll" : "client_panorama.dll";
			const auto Module = reinterpret_cast<std::uintptr_t>(GetModuleHandleA(ModuleName));
			if (!Module) return false;
			auto Pattern = [&](const char* Bytes) { return reinterpret_cast<std::uintptr_t>(GetMemory()->FindPattern(ModuleName, Bytes)); };
			Create = reinterpret_cast<void*>(Pattern("55 8B EC 83 EC 0C 53 56 8B F2 89 75 F8 57 85 F6 75 09"));
			Set = reinterpret_cast<SetPoint>(Pattern("55 8B EC 53 8B 5D 0C 56 8B F1 F6 86"));
			StopFn = reinterpret_cast<StopEmission>(Pattern("55 8B EC 51 57 8B F9 8B 47 48 85 C0 0F 84 0C 01"));
			Cache = reinterpret_cast<Precache>(Pattern("55 8B EC 83 E4 F8 51 53 56 8B F1 57 8A 86 5A 02 00 00 A8 01"));
			const auto Smoke = Pattern("55 8B EC 51 56 8B 35 ? ? ? ? 8B CE 68 ? ? ? ? E8 ? ? ? ? 84 C0");
			if (!Create || !Set || !StopFn || !Cache || !Smoke || !Bytes(Smoke + 0x28, { 0xE8 }))
			{
				std::puts("[KING] Particle weather unavailable: Weather.lua's client signatures do not match this build.");
				return false;
			}
			Dictionary = Read<std::uintptr_t>(Smoke + 7);
			Find = reinterpret_cast<FindIndex>(CallTarget(Smoke + 0x28));
			if (!Accessible(Dictionary, 4) || !Accessible(reinterpret_cast<std::uintptr_t>(Find), 1)) return false;
			// These are the Lua file's build-specific operator locations, accepted only
			// when the actual loaded module and scalar method pointers match.
			if (reinterpret_cast<std::uintptr_t>(Create) == Module + 0x32BCB0
				&& Accessible(Module + 0xD0765C - 4, 38 * 4)
				&& Read<std::uintptr_t>(Module + 0xD0765C + 29 * 4) == Module + 0x9616C0)
			{
				CullVtable = Module + 0xD0765C;
				for (int N = 0; N < 38; ++N) Quiet[N] = Read<std::uintptr_t>(CullVtable - 4 + N * 4);
				Quiet[30] = reinterpret_cast<std::uintptr_t>(&QuietScalar);
				Quiet[31] = reinterpret_cast<std::uintptr_t>(&QuietBlock);
			}
			if (Accessible(Module + 0xD0841C, 30 * 4)
				&& Read<std::uintptr_t>(Module + 0xD0841C + 29 * 4) == Module + 0x9590D0)
				RadiusVtable = Module + 0xD0841C;
			FindOptionalInterfaces();
			Available = true;
			return true;
		}

		bool AllowPrecipitation(bool Enabled) override
		{
			if (!Enabled)
			{
				if (CullChanged)
					for (const char* Name : Culled)
						EachInitializer(Definition(Name, false), reinterpret_cast<std::uintptr_t>(Quiet.data() + 1),
							[&](std::uintptr_t Operator, int) { Write(Operator, CullVtable); });
				CullChanged = false;
				return true;
			}
			if (!Ready() || !CullVtable)
			{
				if (!CullWarning) std::puts("[KING] Particle weather unavailable: the Lua rain-volume initializer does not match this client build.");
				CullWarning = true;
				return false;
			}
			return true;
		}

		WeatherEffect Spawn(const char* Name, const Vector& Position) override
		{
			if (!Ready()) return {};
			const auto Def = Definition(Name);
			if (!Def)
			{
				if (MissingDefinitions.insert(Name).second)
					std::printf("[KING] Weather particle definition '%s' is missing on this map.\n", Name);
				return {};
			}
			PrepareCull(Name, Def);
			const auto Created = reinterpret_cast<std::uintptr_t>(CreateWeatherParticle(Create, reinterpret_cast<void*>(Def), &Position));
			WeatherEffect Result{ Created, Read<std::uintptr_t>(Created) };
			if (!Alive(Result)) return {};
			Set(reinterpret_cast<void*>(Created), 0, &Position);
			return Result;
		}
		bool Alive(WeatherEffect& Effect) override
		{
			if (!Effect) return false;
			if (!Effect.Vtable || !Accessible(Effect.Address, 0x4E4))
			{
				Effect.Gone = true;
				return false;
			}
			const auto* Object = reinterpret_cast<const unsigned char*>(Effect.Address);
			std::uintptr_t Vtable;
			int Slot;
			std::memcpy(&Vtable, Object, sizeof(Vtable));
			std::memcpy(&Slot, Object + 0x4E0, sizeof(Slot));
			const bool Valid = Vtable == Effect.Vtable && Slot == -1 && (Object[0x3B0] & 2) == 0;
			if (!Valid) Effect.Gone = true;
			return Valid;
		}
		bool SetPoints(WeatherEffect& Effect, int First, std::span<const Vector> Positions) override
		{
			if (!Alive(Effect)) return false;
			for (const Vector& Position : Positions)
				Set(reinterpret_cast<void*>(Effect.Address), First++, &Position);
			return true;
		}
		void Stop(WeatherEffect& Effect, bool Remove) override
		{
			if (Alive(Effect)) StopFn(reinterpret_cast<void*>(Effect.Address + 0x10), 0, Remove ? 1 : 0, 1, 0);
			Effect = {};
		}
		void PrepareLightning() override
		{
			if (!Ready()) return;
			if (RadiusVtable)
			{
				for (const char* Name : Lightning)
					EachInitializer(Definition(Name, false), RadiusVtable, [&](std::uintptr_t Operator, int Index)
					{
						if (std::ranges::any_of(RadiusEdits, [&](const RadiusEdit& Edit) { return Edit.Initializer == Operator; }))
							return;
						if (!Accessible(Operator + 0x5C, 8, true)) return;
						const float Min = Read<float>(Operator + 0x5C);
						const float Max = Read<float>(Operator + 0x60);
						if (!std::isfinite(Min) || !std::isfinite(Max)) return;
						RadiusEdits.push_back({ Name, Index, Operator, Min, Max });
						Write(Operator + 0x5C, Min * 0.5f);
						Write(Operator + 0x60, Max * 0.5f);
					});
			}
			// Precache the root once. The engine handles its child effects.
			Definition("storm_lightning_01");
		}
		void Flash(const Vector& Position, float Radius, int Exponent, float Duration, float GameTime) override
		{
			if (!Lights || Duration <= 0) return;
			auto Light = GetMemory()->Call<DynamicLight*>(Lights, 4, 0x57454154);
			if (!Accessible(reinterpret_cast<std::uintptr_t>(Light), sizeof(DynamicLight), true)) return;
			Light->Origin = Position;
			Light->Radius = Radius;
			Light->R = 200; Light->G = 215; Light->B = 255;
			Light->Exponent = static_cast<signed char>(Exponent);
			Light->Die = GameTime + Duration;
			Light->Decay = Radius / Duration;
			LastLight = Light;
		}
		float Trace(const Vector& From, const Vector& To, int SkipEntity) override
		{
			auto I = GetInterfaces();
			if (!I->Trace) return 1;
			Ray R;
			R.Init(From, To);
			CTraceFilter Filter(I->EntityList->GetClientEntity(SkipEntity));
			CGameTrace Result{};
			I->Trace->TraceRay(R, MASK_SOLID, &Filter, &Result);
			return Result.Fraction;
		}
		int Play(const char* Sample, float Level) override
		{
			if (!Sound || !Sample || Level <= 0) return 0;
			if (!CachedSounds.contains(Sample))
			{
				if (MissingSounds.contains(Sample)) return 0;
				if (!GetMemory()->Call<bool>(Sound, 0, Sample, true, true)) { MissingSounds.insert(Sample); return 0; }
				CachedSounds.insert(Sample);
			}
			return GetMemory()->Call<int>(Sound, 12, Sample, std::clamp(Level, 0.f, 1.f), 100, 0, 0.f);
		}
		bool Playing(int Guid) override { return Sound && Guid > 0 && GetMemory()->Call<bool>(Sound, 15, Guid); }
		void StopSound(int Guid) override { if (Sound && Guid > 0) GetMemory()->Call<void>(Sound, 16, Guid, false); }
		void Volume(int Guid, float Level) override { if (Sound && Guid > 0) GetMemory()->Call<void>(Sound, 17, Guid, Level); }
		void ForgetLevel() override
		{
			AllowPrecipitation(false);
			RestoreRadius();
			CachedSounds.clear();
			MissingSounds.clear();
			MissingDefinitions.clear();
			LastLight = nullptr;
		}
		void Shutdown() override
		{
			AllowPrecipitation(false);
			RestoreRadius();
			if (LastLight && Accessible(reinterpret_cast<std::uintptr_t>(LastLight), sizeof(DynamicLight), true)
				&& LastLight->Key == 0x57454154) { LastLight->Die = 0; LastLight->Radius = 0; }
			LastLight = nullptr;
			CachedSounds.clear();
			MissingSounds.clear();
			MissingDefinitions.clear();
		}
	};
}

IWeatherEffects& GetEngineWeatherEffects()
{
	static EngineWeatherEffects Effects;
	return Effects;
}
