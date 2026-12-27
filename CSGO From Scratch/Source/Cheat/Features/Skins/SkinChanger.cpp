#include "SkinChanger.h"

#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/NetVars/NetVars.h>
#include <Core/Hooks/Hooks/FrameStageNotify.h>
#include <Utility/Memory/Memory.h>
#include <Utility/Memory/FNV.h>
#include <MinHook/Include/MinHook.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CClientClass.h>
#include <Volvo/Classes/CRecvTable.h>
#include <Volvo/Interfaces/IVModelInfo.h>

#include <ImGui/imgui.h>
#include <Core/Assets/GameAssets.h>
#include <Core/Menu/Widgets.h>

#include <Windows.h>

#include <algorithm>
#include <array>
#include <unordered_set>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

SkinChanger* GetSkinChanger()
{
	static SkinChanger GSkinChanger{};
	return &GSkinChanger;
}

namespace
{
	// ---- what can be skinned

	struct WeaponDef { short Def; const char* Name; const char* Class; };   // Class: the name the game's image files use
	constexpr WeaponDef kWeapons[] =
	{
		{ 7, "AK-47", "weapon_ak47" }, { 16, "M4A4", "weapon_m4a1" }, { 60, "M4A1-S", "weapon_m4a1_silencer" }, { 9, "AWP", "weapon_awp" },
		{ 1, "Desert Eagle", "weapon_deagle" }, { 61, "USP-S", "weapon_usp_silencer" }, { 4, "Glock-18", "weapon_glock" },
		{ 32, "P2000", "weapon_hkp2000" }, { 36, "P250", "weapon_p250" },
		{ 63, "CZ75-Auto", "weapon_cz75a" }, { 64, "R8 Revolver", "weapon_revolver" }, { 2, "Dual Berettas", "weapon_elite" },
		{ 3, "Five-SeveN", "weapon_fiveseven" }, { 30, "Tec-9", "weapon_tec9" },
		{ 8, "AUG", "weapon_aug" }, { 39, "SG 553", "weapon_sg556" }, { 10, "FAMAS", "weapon_famas" }, { 13, "Galil AR", "weapon_galilar" },
		{ 40, "SSG 08", "weapon_ssg08" }, { 38, "SCAR-20", "weapon_scar20" }, { 11, "G3SG1", "weapon_g3sg1" },
		{ 17, "MAC-10", "weapon_mac10" }, { 34, "MP9", "weapon_mp9" }, { 33, "MP7", "weapon_mp7" }, { 23, "MP5-SD", "weapon_mp5sd" },
		{ 24, "UMP-45", "weapon_ump45" }, { 19, "P90", "weapon_p90" }, { 26, "PP-Bizon", "weapon_bizon" },
		{ 25, "XM1014", "weapon_xm1014" }, { 27, "MAG-7", "weapon_mag7" }, { 29, "Sawed-Off", "weapon_sawedoff" }, { 35, "Nova", "weapon_nova" },
		{ 14, "M249", "weapon_m249" }, { 28, "Negev", "weapon_negev" },
	};
	constexpr int kWeaponCount = static_cast<int>(sizeof(kWeapons) / sizeof(kWeapons[0]));
	static_assert(kWeaponCount <= 64, "Config::Skins::Weapons has 64 slots");

	// Model is the part between "v_knife_" / "w_knife_" and ".mdl"
	// Event is the name the kill feed has an icon for (player_death "weapon")
	struct KnifeDef { short Def; const char* Name; const char* Model; const char* Event; };
	constexpr KnifeDef kKnives[] =
	{
		{ 500, "Bayonet", "bayonet", "bayonet" }, { 503, "Classic Knife", "css", "knife_css" },
		{ 505, "Flip Knife", "flip", "knife_flip" }, { 506, "Gut Knife", "gut", "knife_gut" },
		{ 507, "Karambit", "karam", "knife_karambit" }, { 508, "M9 Bayonet", "m9_bay", "knife_m9_bayonet" },
		{ 509, "Huntsman Knife", "tactical", "knife_tactical" }, { 512, "Falchion Knife", "falchion_advanced", "knife_falchion" },
		{ 514, "Bowie Knife", "survival_bowie", "knife_survival_bowie" }, { 515, "Butterfly Knife", "butterfly", "knife_butterfly" },
		{ 516, "Shadow Daggers", "push", "knife_push" }, { 517, "Paracord Knife", "cord", "knife_cord" },
		{ 518, "Survival Knife", "canis", "knife_canis" }, { 519, "Ursus Knife", "ursus", "knife_ursus" },
		{ 520, "Navaja Knife", "gypsy_jackknife", "knife_gypsy_jackknife" }, { 521, "Nomad Knife", "outdoor", "knife_outdoor" },
		{ 522, "Stiletto Knife", "stiletto", "knife_stiletto" }, { 523, "Talon Knife", "widowmaker", "knife_widowmaker" },
		{ 525, "Skeleton Knife", "skeleton", "knife_skeleton" },
	};
	constexpr int kKnifeCount = static_cast<int>(sizeof(kKnives) / sizeof(kKnives[0]));

	struct GloveDef { short Def; const char* Name; const char* Model; const char* Class; };
	constexpr GloveDef kGloves[] =
	{
		{ 5027, "Bloodhound Gloves", "models/weapons/v_models/arms/glove_bloodhound/v_glove_bloodhound.mdl", "studded_bloodhound_gloves" },
		{ 5030, "Sport Gloves", "models/weapons/v_models/arms/glove_sporty/v_glove_sporty.mdl", "sporty_gloves" },
		{ 5031, "Driver Gloves", "models/weapons/v_models/arms/glove_slick/v_glove_slick.mdl", "slick_gloves" },
		{ 5032, "Hand Wraps", "models/weapons/v_models/arms/glove_handwrap_leathery/v_glove_handwrap_leathery.mdl", "leather_handwraps" },
		{ 5033, "Moto Gloves", "models/weapons/v_models/arms/glove_motorcycle/v_glove_motorcycle.mdl", "motorcycle_gloves" },
		{ 5034, "Specialist Gloves", "models/weapons/v_models/arms/glove_specialist/v_glove_specialist.mdl", "specialist_gloves" },
		{ 5035, "Hydra Gloves", "models/weapons/v_models/arms/glove_bloodhound/v_glove_bloodhound_hydra.mdl", "studded_hydra_gloves" },
		{ 4725, "Broken Fang Gloves", "models/weapons/v_models/arms/glove_bloodhound/v_glove_bloodhound_brokenfang.mdl", "studded_brokenfang_gloves" },
	};
	constexpr int kGloveCount = static_cast<int>(sizeof(kGloves) / sizeof(kGloves[0]));

	bool IsWearableClass(const CClientClass* Class)
	{
		return Class && Class->NetworkName && std::strcmp(Class->NetworkName, "CEconWearable") == 0;
	}

	CEntity* FindWearable(IClientEntityList& Entities, unsigned long Handle)
	{
		if (Handle == 0 || Handle == 0xfffffffful) return nullptr;
		auto* Entity = Entities.GetClientEntityFromHandle(Handle);
		return Entity && IsWearableClass(Entity->GetClientClass()) ? Entity : nullptr;
	}

	bool IsKnifeDef(int Def)
	{
		return Def == 41 || Def == 42 || Def == 59 || Def == 80 || (Def >= 500 && Def <= 530);
	}

	int SlotForDef(int Def)
	{
		for (int I = 0; I < kWeaponCount; ++I)
			if (kWeapons[I].Def == Def) return I;
		return -1;
	}

	const KnifeDef* SelectedKnife()
	{
		const int Sel = GetConfig()->Skins.Knife;
		return (Sel > 0 && Sel <= kKnifeCount) ? &kKnives[Sel - 1] : nullptr;
	}

	// ---- reading the game's memory

	template <class T>
	T& At(void* Base, size_t Offset)
	{
		return *reinterpret_cast<T*>(reinterpret_cast<std::uint8_t*>(Base) + Offset);
	}

	bool Readable(const void* P, size_t N)
	{
		return P && reinterpret_cast<std::uintptr_t>(P) > 0x10000 && !IsBadReadPtr(P, N);
	}

	// CUtlString: the first member is the char*
	std::string Str(void* Object, size_t Offset)
	{
		const char* P = At<const char*>(Object, Offset);
		if (!Readable(P, 1)) return {};
		return std::string(P, strnlen(P, 128));
	}

	// CEconItemSystem (client.dll). ItemSystem() is `mov eax, [global]; test eax, eax; jnz ...`
	std::uint8_t* GetItemSystem()
	{
		static std::uint8_t* Address = GetMemory()->FindPattern("client.dll",
			"A1 ? ? ? ? 85 C0 75 53 A1 ? ? ? ? 56 68 E8 07 00 00 8B 08 8B 01 FF 50 04");
		if (!Address) return nullptr;

		auto Global = *reinterpret_cast<std::uint8_t***>(Address + 1);
		return Readable(Global, 4) ? *Global : nullptr;
	}

	// CUtlMap<K, V> is a CUtlRBTree: { lessfunc, memory ptr, alloc, grow, root, count, first free,
	// last alloc, elements }. A node is 16 bytes of links, then key, then value; free nodes have
	// left == their own index.
	template <class Fn>
	void ForEachNode(std::uint8_t* Map, size_t Stride, Fn&& F)
	{
		if (!Readable(Map, 0x24)) return;

		std::uint8_t* Elements = At<std::uint8_t*>(Map, 0x20);
		const int Count = At<int>(Map, 0x14);
		const int Alloc = At<int>(Map, 0x08);
		int Last = At<int>(Map, 0x1C);

		if (Count <= 0 || Count > 200000 || Alloc < Count) return;
		if (Last < 0 || Last >= Alloc) Last = Count - 1;

		int Seen = 0;
		for (int I = 0; I <= Last && Seen < Count; ++I)
		{
			std::uint8_t* Node = Elements + static_cast<size_t>(I) * Stride;
			if (!Readable(Node, Stride)) break;
			if (At<int>(Node, 0) == I) continue;

			++Seen;
			F(Node);
		}
	}

	// ILocalize::Find, vtable 11 (IAppSystem has 9 virtuals, then AddFile, RemoveAll, Find)
	std::string Localized(const char* Token)
	{
		static void* Localize = nullptr;
		static bool Tried = false;
		if (!Tried)
		{
			Tried = true;
			if (HMODULE Module = GetModuleHandleA("localize.dll"))
				if (auto Create = reinterpret_cast<void* (*)(const char*, int*)>(GetProcAddress(Module, "CreateInterface")))
					Localize = Create("Localize_001", nullptr);
		}

		if (!Localize || !Token || !*Token) return {};
		if (*Token == '#') ++Token;

		const wchar_t* Wide = GetMemory()->Call<const wchar_t*>(Localize, 11, Token);
		if (!Readable(Wide, 4) || !*Wide) return {};

		char Out[256];
		const int Length = WideCharToMultiByte(CP_UTF8, 0, Wide, -1, Out, sizeof(Out), nullptr, nullptr);
		return Length > 1 ? std::string(Out) : std::string();
	}

	std::string Lower(std::string S)
	{
		std::transform(S.begin(), S.end(), S.begin(), [](unsigned char C) { return static_cast<char>(std::tolower(C)); });
		return S;
	}

	// ---- models

	int g_ModelGeneration = 0;   // bumped when we leave a server: model indices belong to one connection

	int ModelIndex(const std::string& Path)
	{
		static std::unordered_map<std::string, int> Cache;
		static std::unordered_map<std::string, bool> Warned;
		static int Generation = 0;
		if (Generation != g_ModelGeneration) { Generation = g_ModelGeneration; Cache.clear(); }

		if (const auto It = Cache.find(Path); It != Cache.end()) return It->second;

		const int Index = GetInterfaces()->ModelInfo->GetModelIndex(Path.c_str());
		if (Index > 0)
		{
			Cache[Path] = Index;
			return Index;
		}

		if (!Warned[Path])
		{
			Warned[Path] = true;
			std::cout << "[Skins] model not loaded (not precached on this server?): " << Path << "\n";
		}
		return 0;
	}

	int KnifeViewModelIndex(const KnifeDef& K) { return ModelIndex(std::string("models/weapons/v_knife_") + K.Model + ".mdl"); }
	int KnifeWorldModelIndex(const KnifeDef& K) { return ModelIndex(std::string("models/weapons/w_knife_") + K.Model + ".mdl"); }

	bool HasKnifeWeaponData(short Definition)
	{
		// CBaseCombatWeapon::GetViewModel resolves IWeaponSystem::GetWeaponData (slot 2).
		// Use the same lookup directly, so an unavailable definition never reaches that call on an entity.
		static void* const System = []() -> void*
		{
			auto* Lookup = GetMemory()->FindPattern("client.dll",
				"A1 ? ? ? ? B9 ? ? ? ? 6A 00 FF 50 08 8B 40 30 C2 04 00");
			if (!Lookup) return nullptr;
			auto* Object = At<void*>(Lookup, 6);
			if (Object != At<void*>(Lookup, 1) || !Readable(Object, sizeof(void*))) return nullptr;
			auto* VTable = At<void**>(Object, 0);
			return Readable(VTable, 3 * sizeof(void*)) && VTable[2] ? Object : nullptr;
		}();
		return Definition > 0 && System &&
			GetMemory()->Call<const void*>(System, 2, static_cast<std::uint32_t>(Definition)) != nullptr;
	}

	int QualityFor(bool Knife, const SkinEntry& E)
	{
		if (E.Souvenir) return 12;
		if (Knife) return 3;
		return E.StatTrak ? 9 : 4;
	}

	void WriteSkin(CEntity* Item, int Account, bool Knife, const SkinEntry& E)
	{
		Item->ItemIDHigh() = -1;   // makes the client use the fallback fields below
		Item->AccountID() = Account;
		Item->OriginalOwnerXuidLow() = Account;
		Item->EntityQuality() = QualityFor(Knife, E);
		Item->FallbackPaintKit() = E.PaintKit;
		Item->FallbackSeed() = E.Seed;
		Item->FallbackWear() = E.Wear > 0.0001f ? E.Wear : 0.0001f;
		Item->FallbackStatTrak() = (E.StatTrak && !E.Souvenir) ? E.StatTrakCount : -1;
	}

	// Everything that changes what the skins look like, hashed field by field (not the padding), so a
	// config load / reset / key bind is noticed even though it never went through the menu.
	std::uint32_t SettingsSignature(const decltype(Config::Skins)& S)
	{
		std::uint32_t H = 2166136261u;
		auto Mix = [&](const auto& V)
		{
			const auto* P = reinterpret_cast<const unsigned char*>(&V);
			for (size_t I = 0; I < sizeof(V); ++I) { H ^= P[I]; H *= 16777619u; }
		};
		auto Entry = [&](const SkinEntry& E)
		{
			Mix(E.PaintKit); Mix(E.Wear); Mix(E.Seed); Mix(E.StatTrak); Mix(E.StatTrakCount); Mix(E.Souvenir);
			for (const StickerSlot& St : E.Stickers) { Mix(St.Kit); Mix(St.Wear); Mix(St.Scale); Mix(St.Rotation); }
		};

		Mix(S.Enabled); Mix(S.Knife); Mix(S.GloveModel); Mix(S.AgentT); Mix(S.AgentCT);
		Entry(S.KnifeSkin);
		Entry(S.GloveSkin);
		for (const SkinEntry& E : S.Weapons) Entry(E);
		return H ? H : 1u;
	}

	bool HasStickers(const SkinEntry& E)
	{
		for (const StickerSlot& St : E.Stickers)
			if (St.Kit > 0) return true;
		return false;
	}

	// ---- stickers

	// CBaseAttributableItem::m_AttributeManager.m_Item: the weapon's CEconItemView (the dumper keeps
	// the offset of embedded tables too)
	std::uint32_t EconItemOffset()
	{
		static const std::uint32_t Offset = []
		{
			const auto& Data = GetNetVars()->Data;
			const auto It = Data.find(FNV::HashConst("CBaseAttributableItem->m_Item"));
			return It != Data.end() ? It->second : 0u;
		}();
		return Offset;
	}

	// Where IEconItemInterface sits inside CEconItemView (it has CDefaultClientRenderable before it).
	// Read from MSVC's RTTI: each vtable pointer in the object has a complete object locator at
	// vtable[-1] with its offset in the object and the class hierarchy, whose base class list gives
	// IEconItemInterface's offset (mdisp). -1 if it can't be confirmed.
	int FindEconInterfaceOffset(std::uint8_t* Item)
	{
		for (int Off = 0; Off <= 0x20; Off += 4)
		{
			void** VTable = At<void**>(Item, Off);
			if (!Readable(VTable - 1, 4)) continue;

			auto Locator = static_cast<std::uint8_t*>(VTable[-1]);
			if (!Readable(Locator, 20) || At<int>(Locator, 0) != 0 || At<int>(Locator, 4) != Off) continue;

			std::uint8_t* Hierarchy = At<std::uint8_t*>(Locator, 16);
			if (!Readable(Hierarchy, 16)) continue;

			const int Count = At<int>(Hierarchy, 8);
			std::uint8_t** Bases = At<std::uint8_t**>(Hierarchy, 12);
			if (Count <= 0 || Count > 64 || !Readable(Bases, Count * 4)) continue;

			for (int B = 0; B < Count; ++B)
			{
				std::uint8_t* Base = Bases[B];
				if (!Readable(Base, 12)) continue;
				std::uint8_t* Type = At<std::uint8_t*>(Base, 0);
				if (!Readable(Type, 8 + 26)) continue;

				const char* Name = reinterpret_cast<const char*>(Type + 8);
				if (std::strncmp(Name, ".?AVIEconItemInterface@@", 25) == 0 && At<int>(Base, 8) == Off)
					return Off;
			}
		}
		return -1;
	}

	int EconInterfaceOffset = -2;   // -2: not looked for yet

	using StickerFloatFn = float(__thiscall*)(void*, int, int, float);
	using StickerIntFn = unsigned int(__thiscall*)(void*, int, int, unsigned int);
	StickerFloatFn StickerFloatOriginal = nullptr;
	StickerIntFn StickerIntOriginal = nullptr;

	// the local weapons that get stickers, by their IEconItemInterface pointer (rebuilt every net update)
	struct StickerTarget
	{
		const void* Item;
		StickerSlot Slots[MaxStickers];
	};
	std::mutex StickerLock;
	std::vector<StickerTarget> StickerTargets;

	bool FindSticker(const void* Item, int Slot, StickerSlot& Out)
	{
		std::lock_guard Lock(StickerLock);
		for (const StickerTarget& T : StickerTargets)
			if (T.Item == Item)
			{
				Out = (Slot >= 0 && Slot < MaxStickers) ? T.Slots[Slot] : StickerSlot{};
				return true;
			}
		return false;
	}

	// EStickerAttributeType: 0 id, 1 wear, 2 scale, 3 rotation
	float __fastcall StickerFloatHook(void* This, void*, int Slot, int Type, float Default)
	{
		StickerSlot St;
		if (FindSticker(This, Slot, St))
		{
			if (St.Kit <= 0) return Default;
			switch (Type)
			{
			case 1: return St.Wear;
			case 2: return St.Scale;
			case 3: return St.Rotation;
			default: break;
			}
		}
		return StickerFloatOriginal(This, Slot, Type, Default);
	}

	unsigned int __fastcall StickerIntHook(void* This, void*, int Slot, int Type, unsigned int Default)
	{
		StickerSlot St;
		if (Type == 0 && FindSticker(This, Slot, St))
			return static_cast<unsigned int>((std::max)(St.Kit, 0));   // our weapon: only our stickers
		return StickerIntOriginal(This, Slot, Type, Default);
	}

	bool NetVarsPresent()
	{
		static const char* Needed[] =
		{
			"CBaseAttributableItem->m_iItemIDHigh", "CBaseAttributableItem->m_iAccountID",
			"CBaseAttributableItem->m_iEntityQuality", "CBaseAttributableItem->m_nFallbackPaintKit",
			"CBaseAttributableItem->m_nFallbackSeed", "CBaseAttributableItem->m_flFallbackWear",
			"CBaseAttributableItem->m_nFallbackStatTrak", "CBaseAttributableItem->m_iItemDefinitionIndex",
			"CBaseEntity->m_nModelIndex", "CBaseCombatWeapon->m_hWeaponWorldModel", "CBaseViewModel->m_hWeapon",
			"CBasePlayer->m_hViewModel[0]", "CBaseCombatCharacter->m_hMyWeapons", "CBaseCombatCharacter->m_hMyWearables",
		};

		bool Ok = true;
		for (const char* Name : Needed)
			if (!GetNetVars()->Data.contains(FNV::Hash(Name)))
			{
				std::cout << "[Skins] netvar missing: " << Name << "\n";
				Ok = false;
			}
		return Ok;
	}

	// ---- knife animations
	//
	// Every knife model has its own animation order. The server sends sequences for the default
	// knife, so they are mapped onto the new model (same tables the community has used for years;
	// the newer knives share the butterfly layout, the classic knife has the default one).

	int Random(int Low, int High) { return Low + std::rand() % (High - Low + 1); }

	enum
	{
		SEQ_DRAW = 0, SEQ_IDLE1 = 1, SEQ_IDLE2 = 2, SEQ_LIGHT_MISS1 = 3, SEQ_LIGHT_MISS2 = 4,
		SEQ_HEAVY_MISS1 = 9, SEQ_HEAVY_HIT1 = 10, SEQ_HEAVY_BACKSTAB = 11, SEQ_LOOKAT01 = 12,
	};

	int RemapSequence(short Def, int Seq)
	{
		switch (Def)
		{
		case 515: // butterfly
			switch (Seq)
			{
			case SEQ_DRAW: return Random(0, 1);
			case SEQ_LOOKAT01: return Random(13, 15);
			default: return Seq + 1;
			}
		case 512: // falchion
			switch (Seq)
			{
			case SEQ_IDLE2: return 1;
			case SEQ_HEAVY_MISS1: return Random(8, 9);
			case SEQ_LOOKAT01: return Random(12, 13);
			case SEQ_DRAW: case SEQ_IDLE1: return Seq;
			default: return Seq - 1;
			}
		case 516: // shadow daggers
			switch (Seq)
			{
			case SEQ_IDLE2: return 1;
			case SEQ_LIGHT_MISS1: case SEQ_LIGHT_MISS2: return Random(2, 6);
			case SEQ_HEAVY_MISS1: return Random(11, 12);
			case SEQ_HEAVY_HIT1: case SEQ_HEAVY_BACKSTAB: case SEQ_LOOKAT01: return Seq + 3;
			case SEQ_DRAW: case SEQ_IDLE1: return Seq;
			default: return Seq + 2;
			}
		case 514: // bowie
			switch (Seq)
			{
			case SEQ_DRAW: case SEQ_IDLE1: return Seq;
			case SEQ_IDLE2: return 1;
			default: return Seq - 1;
			}
		case 517: case 518: case 519: case 520: case 521: case 522: case 523: case 525: // ursus layout
			switch (Seq)
			{
			case SEQ_DRAW: return Random(0, 1);
			case SEQ_LOOKAT01: return Random(13, 14);
			default: return Seq + 1;
			}
		default:
			return Seq;
		}
	}

	// DVariant / CRecvProxyData as the game lays them out (the union holds an int64, so it is 8-aligned)
	struct RecvProxyData
	{
		const void* Prop;
		union { float Float; long Int; char* String; void* Data; float Vector[3]; long long Int64; } Value;
		int Type;
		int Element;
		int ObjectID;
	};
	using RecvProxyFn = void(__cdecl*)(const RecvProxyData*, void*, void*);

	RecvProxyFn OriginalSequenceProxy = nullptr;
	CRecvProp* SequenceProp = nullptr;

	void __cdecl SequenceProxy(const RecvProxyData* Data, void* Struct, void* Out)
	{
		RecvProxyData Copy = *Data;

		const auto& S = GetConfig()->Skins;
		if (S.Enabled && S.Knife > 0)
		{
			auto I = GetInterfaces();
			CEntity* Local = CEntity::GetLocalPlayer();
			CEntity* ViewModel = reinterpret_cast<CEntity*>(Struct);

			if (Local && ViewModel && ViewModel == I->EntityList->GetClientEntityFromHandle(Local->ViewModelHandle()))
			{
				CEntity* Weapon = I->EntityList->GetClientEntityFromHandle(ViewModel->ViewModelWeapon());
				if (Weapon && IsKnifeDef(Weapon->GetItemDefinitionIndex()))
					if (const KnifeDef* K = SelectedKnife(); K && KnifeViewModelIndex(*K) > 0)
						Copy.Value.Int = RemapSequence(K->Def, static_cast<int>(Copy.Value.Int));
			}
		}

		OriginalSequenceProxy(&Copy, Struct, Out);
	}
}

// ---------------------------------------------------------------------------------------------

void SkinChanger::Dump()
{
	DumpRequested = false;

	std::uint8_t* System = GetItemSystem();
	if (!System)
	{
		++DumpFailed;
		std::cout << "[Skins] item system not found\n";
		return;
	}

	std::vector<SkinKit> NewKits;
	std::unordered_map<int, std::vector<int>> NewPerDef;

	// CPaintKit map: key = id, value = CPaintKit*. +0 id, +4 name, +0x24 localization tag, +0x78 rarity
	ForEachNode(System + 0x28C, 24, [&](std::uint8_t* Node)
	{
		const int Key = At<int>(Node, 16);
		std::uint8_t* Kit = At<std::uint8_t*>(Node, 20);
		if (Key <= 0 || !Readable(Kit, 0x80) || At<int>(Kit, 0) != Key) return;

		SkinKit K;
		K.Id = Key;
		K.Internal = Str(Kit, 0x04);
		K.Rarity = At<int>(Kit, 0x78);
		if (K.Internal.empty()) return;

		K.Display = Localized(Str(Kit, 0x24).c_str());
		if (K.Display.empty()) K.Display = K.Internal;
		K.Lower = Lower(K.Display + " " + K.Internal + " " + std::to_string(K.Id));
		NewKits.push_back(std::move(K));
	});

	// alternate icon map: key = (def << 16) + (paint kit << 2) + wear, one entry per finish a weapon has
	ForEachNode(System + 0x220, 120, [&](std::uint8_t* Node)
	{
		const std::uint64_t Key = At<std::uint64_t>(Node, 16);
		if (Key >> 32) return;   // stickers and such

		const int Def = static_cast<int>((Key >> 16) & 0xFFFF);
		const int Paint = static_cast<int>((Key & 0xFFFF) >> 2);
		if (Paint > 0) NewPerDef[Def].push_back(Paint);
	});

	for (auto& [Def, Ids] : NewPerDef)
	{
		std::sort(Ids.begin(), Ids.end());
		Ids.erase(std::unique(Ids.begin(), Ids.end()), Ids.end());
	}

	std::sort(NewKits.begin(), NewKits.end(), [](const SkinKit& A, const SkinKit& B) { return A.Lower < B.Lower; });

	if (NewKits.empty())
	{
		++DumpFailed;
		std::cout << "[Skins] no paint kits found (item system layout differs in this build)\n";
		return;
	}

	std::cout << "[Skins] dumped " << NewKits.size() << " skins, finishes for " << NewPerDef.size() << " items\n";

	DumpStickers(System);

	std::lock_guard Lock(KitLock);
	Kits = std::move(NewKits);
	KitsPerDef = std::move(NewPerDef);
	KitIndex.clear();
	for (size_t I = 0; I < Kits.size(); ++I) KitIndex[Kits[I].Id] = I;
	Dumped = true;
	DumpFailed = 0;
}

// ---- sticker kits

namespace
{
	// CStickerKit (econ_item_schema.h): +0 id, +4 rarity, then 16-byte CUtlStrings: name, description,
	// item name ("#StickerKit_..."), material path, ..., inventory image ("econ/stickers/..."). The
	// strings are found by what they start with, so an extra or missing one doesn't matter.
	bool ReadStickerKit(std::uint8_t* Node, StickerKitInfo& Out)
	{
		const int Key = At<int>(Node, 16);
		std::uint8_t* Kit = At<std::uint8_t*>(Node, 20);
		if (Key <= 0 || !Readable(Kit, 0x88) || At<int>(Kit, 0) != Key) return false;

		std::string ItemName, Image, Material;
		for (size_t Off = 0x08; Off <= 0x78; Off += 0x10)
		{
			const std::string Text = Str(Kit, Off);
			if (ItemName.empty() && Text.rfind("#StickerKit_", 0) == 0)
			{
				ItemName = Text;
				Material = Str(Kit, Off + 0x10);   // sMaterialPath follows sItemName
			}
			else if (Image.empty() && Text.rfind("econ/", 0) == 0) Image = Text;
		}
		if (ItemName.empty()) return false;   // sprays and patches use other tokens

		const std::string Internal = Str(Kit, 0x08);
		Out.Id = Key;
		Out.Rarity = At<int>(Kit, 4);
		Out.Image = Image;
		Out.Material = Material;
		Out.Display = Localized(ItemName.c_str());
		if (Out.Display.empty()) Out.Display = Internal.empty() ? ItemName : Internal;
		Out.Lower = Lower(Out.Display + " " + Internal + " " + std::to_string(Key));
		return true;
	}

	// a CUtlMap of sticker kits? Only its first nodes are looked at.
	bool LooksLikeStickerMap(std::uint8_t* Map)
	{
		if (!Readable(Map, 0x24)) return false;

		std::uint8_t* Elements = At<std::uint8_t*>(Map, 0x20);
		const int Count = At<int>(Map, 0x14);
		const int Alloc = At<int>(Map, 0x08);
		if (Count < 50 || Count > 100000 || Alloc < Count || !Readable(Elements, 24 * 16)) return false;

		int Tried = 0, Good = 0;
		for (int I = 0; I < 64 && Tried < 16; ++I)
		{
			std::uint8_t* Node = Elements + static_cast<size_t>(I) * 24;
			if (!Readable(Node, 24)) break;
			if (At<int>(Node, 0) == I) continue;   // free node

			++Tried;
			StickerKitInfo Kit;
			if (ReadStickerKit(Node, Kit)) ++Good;
		}
		return Tried >= 8 && Good * 2 >= Tried;
	}
}

void SkinChanger::DumpStickers(std::uint8_t* System)
{
	// m_mapStickerKits comes right after m_mapPaintKits (+0x28C, 0x24 bytes); look around if this
	// build has it somewhere else
	static int MapOffset = -1;
	if (MapOffset < 0 || !LooksLikeStickerMap(System + MapOffset))
	{
		MapOffset = -1;
		if (LooksLikeStickerMap(System + 0x2B0)) MapOffset = 0x2B0;
		else
			for (int Off = 0x100; Off <= 0x600; Off += 4)
				if (Off != 0x28C && LooksLikeStickerMap(System + Off)) { MapOffset = Off; break; }
	}

	if (MapOffset < 0)
	{
		std::cout << "[Skins] sticker list not found in this build (stickers can still be set by id)\n";
		return;
	}

	std::vector<StickerKitInfo> New;
	ForEachNode(System + MapOffset, 24, [&](std::uint8_t* Node)
	{
		StickerKitInfo Kit;
		if (ReadStickerKit(Node, Kit)) New.push_back(std::move(Kit));
	});
	std::sort(New.begin(), New.end(), [](const StickerKitInfo& A, const StickerKitInfo& B) { return A.Lower < B.Lower; });

	std::cout << "[Skins] dumped " << New.size() << " stickers (item system +0x" << std::hex << MapOffset << std::dec << ")\n";

	std::lock_guard Lock(KitLock);
	StickerKits = std::move(New);
	StickerIndex.clear();
	for (size_t I = 0; I < StickerKits.size(); ++I) StickerIndex[StickerKits[I].Id] = I;
}

void SkinChanger::InstallStickerHooks(void* EconItem)
{
	if (EconInterfaceOffset != -2) return;

	auto Item = static_cast<std::uint8_t*>(EconItem);
	EconInterfaceOffset = FindEconInterfaceOffset(Item);
	if (EconInterfaceOffset < 0)
	{
		std::cout << "[Skins] IEconItemInterface not found in CEconItemView (no stickers)\n";
		return;
	}

	// IEconItemInterface: 0 destructor, 1-3 paint kit index / seed / wear, 4 sticker float, 5 sticker int
	void** VTable = At<void**>(Item, EconInterfaceOffset);
	void* FloatTarget = VTable[4];
	void* IntTarget = VTable[5];

	if (MH_CreateHook(FloatTarget, reinterpret_cast<void*>(&StickerFloatHook), reinterpret_cast<void**>(&StickerFloatOriginal)) != MH_OK
		|| MH_CreateHook(IntTarget, reinterpret_cast<void*>(&StickerIntHook), reinterpret_cast<void**>(&StickerIntOriginal)) != MH_OK
		|| MH_EnableHook(FloatTarget) != MH_OK || MH_EnableHook(IntTarget) != MH_OK)
	{
		std::cout << "[Skins] could not hook the sticker functions\n";
		EconInterfaceOffset = -1;
		return;
	}

	std::cout << "[Skins] sticker hooks on (IEconItemInterface at +0x" << std::hex << EconInterfaceOffset << std::dec << ")\n";
}

// ClientState::m_nDeltaTick = -1 makes the next packet request a full update: the server resends every
// entity, the client rebuilds them as new ones and our fields get applied to them from scratch.
void SkinChanger::ForceFullUpdate()
{
	static std::uint8_t* Address = GetMemory()->FindPattern("engine.dll", "A1 ? ? ? ? 33 D2 6A 00 6A 00 33 C9 89 B0");
	if (!Address) return;

	auto Global = *reinterpret_cast<std::uint8_t***>(Address + 1);
	if (!Readable(Global, 4) || !Readable(*Global, 0x178)) return;

	At<int>(*Global, 0x174) = -1;
}

void SkinChanger::ApplyWeapons()
{
	auto I = GetInterfaces();
	auto& S = GetConfig()->Skins;

	CEntity* Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	PlayerInfo Info{};
	int Account = 0;
	if (I->Engine->GetPlayerInfo(I->Engine->GetLocalPlayer(), &Info))
		Account = static_cast<int>(Info.XUID & 0xFFFFFFFF);

	std::uint32_t Signature = 0;
	std::vector<StickerTarget> NewTargets;
	const KnifeDef* Knife = SelectedKnife();
	const int KnifeView = Knife ? KnifeViewModelIndex(*Knife) : 0;
	const int KnifeWorld = KnifeView > 0 ? KnifeWorldModelIndex(*Knife) : 0;
	const bool KnifeDefinitionReady = KnifeView > 0 && HasKnifeWeaponData(Knife->Def);
	const unsigned long* Handles = &Local->MyWeapons();
	for (int N = 0; N < 64; ++N)
	{
		const unsigned long Handle = Handles[N];
		if (Handle == 0xFFFFFFFF || !Handle) continue;

		CEntity* Weapon = I->EntityList->GetClientEntityFromHandle(Handle);
		if (!Weapon) continue;

		const short Def = Weapon->GetItemDefinitionIndex();
		Signature = Signature * 131u + static_cast<std::uint32_t>(Handle) + (IsKnifeDef(Def) ? 1u : static_cast<std::uint32_t>(Def) << 8);

		if (IsKnifeDef(Def))
		{
			if (KnifeView > 0)
			{
				if (KnifeDefinitionReady)
				{
					if (Def != Knife->Def)
					{
						KnifeDefinitions.try_emplace(Handle, KnifeDefinitionOverride{ Def, Knife->Def });
						Weapon->GetItemDefinitionIndex() = Knife->Def;
					}
					WriteSkin(Weapon, Account, true, S.KnifeSkin);
				}
				else
				{
					static std::unordered_set<short> Warned;
					if (Warned.insert(Knife->Def).second)
						std::cout << "[Skins] " << Knife->Name << " weapon data unavailable; using the model and animations only\n";
				}

				Weapon->ModelIndex() = KnifeView;
				const unsigned long WorldHandle = Weapon->WeaponWorldModel();
				if (KnifeWorld > 0 && WorldHandle != 0xFFFFFFFF)
					if (CEntity* WorldModel = I->EntityList->GetClientEntityFromHandle(WorldHandle))
						WorldModel->ModelIndex() = KnifeWorld;
			}
			else if (!Knife && S.KnifeSkin.PaintKit > 0)
				WriteSkin(Weapon, Account, true, S.KnifeSkin);
			continue;
		}

		const int Slot = SlotForDef(Def);

		// stickers are answered by the hooks for this weapon's item from now on
		if (Slot >= 0 && HasStickers(S.Weapons[Slot]) && EconItemOffset())
		{
			std::uint8_t* Item = reinterpret_cast<std::uint8_t*>(Weapon) + EconItemOffset();
			InstallStickerHooks(Item);
			if (EconInterfaceOffset >= 0)
			{
				StickerTarget Target{ Item + EconInterfaceOffset, {} };
				std::copy(std::begin(S.Weapons[Slot].Stickers), std::end(S.Weapons[Slot].Stickers), Target.Slots);
				NewTargets.push_back(Target);
			}
		}

		if (Slot < 0 || S.Weapons[Slot].PaintKit <= 0) continue;

		WriteSkin(Weapon, Account, false, S.Weapons[Slot]);
	}

	{
		std::lock_guard Lock(StickerLock);
		StickerTargets = std::move(NewTargets);
	}

	// new or different weapons (buy, respawn, pick up): the HUD has to rebuild its icons for them
	if (Signature != WeaponSignature)
	{
		WeaponSignature = Signature;
		HudRefreshAt[0] = GetTickCount64() + 400;
	}
}

void SkinChanger::RestoreKnifeDefinitions(short KeepDefinition)
{
	auto* List = GetInterfaces()->EntityList;
	for (auto It = KnifeDefinitions.begin(); It != KnifeDefinitions.end();)
	{
		const auto& Change = It->second;
		CEntity* Weapon = List->GetClientEntityFromHandle(It->first);
		if (Weapon && Weapon->GetItemDefinitionIndex() == Change.Replacement)
		{
			if (Change.Replacement == KeepDefinition)
			{
				++It;
				continue;
			}
			Weapon->GetItemDefinitionIndex() = Change.Original;
		}
		It = KnifeDefinitions.erase(It);
	}
}

void SkinChanger::ApplyViewModel()
{
	auto I = GetInterfaces();

	const KnifeDef* K = SelectedKnife();
	if (!K) return;

	CEntity* Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	const unsigned long ViewHandle = Local->ViewModelHandle();
	if (ViewHandle == 0xFFFFFFFF) return;

	CEntity* ViewModel = I->EntityList->GetClientEntityFromHandle(ViewHandle);
	if (!ViewModel) return;

	const unsigned long WeaponHandle = ViewModel->ViewModelWeapon();
	if (WeaponHandle == 0xFFFFFFFF) return;

	CEntity* Weapon = I->EntityList->GetClientEntityFromHandle(WeaponHandle);
	if (!Weapon || !IsKnifeDef(Weapon->GetItemDefinitionIndex())) return;

	if (const int View = KnifeViewModelIndex(*K); View > 0)
		ViewModel->ModelIndex() = View;
}

// The weapon selection HUD (CCSGO_HudWeaponSelection) keeps one icon entry per weapon, built when the
// weapon first shows up. Removing the entries makes it rebuild them from the weapons as they are now.
// All three pieces were found in the running game:
//   - CHud::FindElement(name): `mov ecx, &gHud; call` is how the game itself calls it
//   - the element minus 0xA0 is the weapon list (a CUtlVector at +0x74: memory, alloc, grow, size,
//     elements; 0x34 bytes per entry). Read from the live game: the element also holds a pointer to
//     it at +0x40. It used to be 0x20 in older builds, which is why this checks it looks like a vector
//   - the function that removes an entry returns the index to continue from (index - 1)
void SkinChanger::RefreshHud()
{
	static std::uint8_t* HudRef = GetMemory()->FindPattern("client.dll", "B9 ? ? ? ? E8 ? ? ? ? 8B 5D 08");
	static std::uint8_t* FindElement = GetMemory()->FindPattern("client.dll", "55 8B EC 53 8B 5D 08 56 57 8B F9 33 F6 39 77 28");
	static std::uint8_t* ClearIcon = GetMemory()->FindPattern("client.dll", "55 8B EC 51 53 56 8B 75 08 8B D9 57 6B FE ? 89 5D FC");

	static bool Warned = false;
	if (!HudRef || !FindElement || !ClearIcon)
	{
		if (!Warned) std::cout << "[Skins] HUD functions not found (the weapon HUD will not refresh)\n";
		Warned = true;
		return;
	}

	using FindFn = void* (__thiscall*)(void*, const char*);
	using ClearFn = int(__thiscall*)(void*, int);

	void* Hud = *reinterpret_cast<void**>(HudRef + 1);
	void* Element = reinterpret_cast<FindFn>(FindElement)(Hud, "CCSGO_HudWeaponSelection");
	if (!Element) return;

	std::uint8_t* List = reinterpret_cast<std::uint8_t*>(Element) - 0xA0;
	if (!Readable(List, 0x90)) return;

	const int Size = At<int>(List, 0x80);
	if (Size < 0 || Size > 64 || At<void*>(List, 0x74) != At<void*>(List, 0x84) || At<int>(List, 0x78) < Size)
	{
		if (!Warned) std::cout << "[Skins] weapon HUD list not where expected (the weapon HUD will not refresh)\n";
		Warned = true;
		return;
	}

	for (int I = 0, Guard = 0; I < At<int>(List, 0x80) && Guard < 128; ++I, ++Guard)
		I = reinterpret_cast<ClearFn>(ClearIcon)(List, I);
}

// player_death carries the weapon name the kill feed draws its icon from
void SkinChanger::OnGameEvent(IGameEvent* Event)
{
	auto& S = GetConfig()->Skins;
	if (!Event || !S.Enabled || !GetInterfaces()->Engine->IsInGame()) return;

	const char* Name = Event->GetName();
	if (!Name || std::strcmp(Name, "player_death") != 0) return;

	PlayerInfo Info{};
	if (!GetInterfaces()->Engine->GetPlayerInfo(GetInterfaces()->Engine->GetLocalPlayer(), &Info)) return;
	if (Event->GetInt("attacker") != Info.UserID) return;

	const char* Weapon = Event->GetString("weapon");
	if (!Weapon) return;

	const bool Knife = std::strncmp(Weapon, "knife", 5) == 0 || std::strcmp(Weapon, "bayonet") == 0;

	// StatTrak in "counts up" mode: one more kill. The counter is written onto the weapon every net update,
	// so it shows right away without a full update.
	SkinEntry* Entry = nullptr;
	if (Knife)
		Entry = &S.KnifeSkin;
	else
		for (int I = 0; I < kWeaponCount; ++I)
			if (std::strcmp(Weapon, kWeapons[I].Class + 7) == 0)   // the event says "ak47", the class "weapon_ak47"
			{
				Entry = &S.Weapons[I];
				break;
			}

	// The weapon only reads its StatTrak number when it is created (CEconEntity::InitializeAttributes runs
	// from PostDataUpdate with DATA_UPDATE_CREATED), so a new number needs the weapons rebuilt: the same
	// full update the menu uses, a moment after the kill.
	if (Entry && Entry->StatTrak && Entry->StatTrakMode == 1 && Entry->PaintKit > 0 && Entry->StatTrakCount < 999999)
	{
		++Entry->StatTrakCount;
		MarkDirty();
	}

	if (Knife)
		if (const KnifeDef* K = SelectedKnife())
			Event->SetString("weapon", K->Event);
}

bool __fastcall FireEventClientSideHook(void* This, void* Edx, IGameEvent* Event)
{
	GetSkinChanger()->OnGameEvent(Event);
	return FireEventClientSideOriginal(This, Event);
}

void SkinChanger::ReleaseGlove()
{
	const unsigned long Handle = CreatedGloveHandle;
	CreatedGloveHandle = InvalidGloveHandle;
	AppliedGloveHandle = InvalidGloveHandle;
	GloveAppliedKit = -1;
	GloveAppliedDef = 0;

	auto I = GetInterfaces();
	if (Handle == InvalidGloveHandle || !I->Engine->IsInGame()) return;

	if (CEntity* Local = CEntity::GetLocalPlayer(); Local && Local->MyWearables() == Handle)
		Local->MyWearables() = InvalidGloveHandle;

	// A server entity can reuse the index after a full update or respawn.
	if (FindWearable(*I->EntityList, Handle))
		if (auto* Networkable = I->EntityList->GetClientNetworkableFromHandle(Handle))
			GetMemory()->Call<void>(Networkable, 1);   // IClientNetworkable::Release
}

// The gloves are a CEconWearable in m_hMyWearables[0]. If the player has none, one is created the way
// the engine does it (client class CreateFn) and put there.
void SkinChanger::ApplyGloves()
{
	auto I = GetInterfaces();
	auto& S = GetConfig()->Skins;

	const GloveDef* G = (S.GloveModel > 0 && S.GloveModel <= kGloveCount) ? &kGloves[S.GloveModel - 1] : nullptr;
	if (!G || S.GloveSkin.PaintKit <= 0)
	{
		ReleaseGlove();
		return;
	}

	CEntity* Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	const int Model = ModelIndex(G->Model);
	if (Model <= 0) return;

	PlayerInfo Info{};
	int Account = 0;
	if (I->Engine->GetPlayerInfo(I->Engine->GetLocalPlayer(), &Info))
		Account = static_cast<int>(Info.XUID & 0xFFFFFFFF);

	unsigned long& Wearable = Local->MyWearables();
	auto& Entities = *I->EntityList;

	CEntity* Glove = FindWearable(Entities, Wearable);
	if (Glove && CreatedGloveHandle != InvalidGloveHandle && Wearable != CreatedGloveHandle)
		ReleaseGlove();

	// Reattach our wearable only while its original handle and class still resolve.
	if (!Glove && CreatedGloveHandle != InvalidGloveHandle)
	{
		Glove = FindWearable(Entities, CreatedGloveHandle);
		if (Glove) Wearable = CreatedGloveHandle;
		else CreatedGloveHandle = InvalidGloveHandle;
	}

	bool Created = false;
	void* Networkable = Glove ? Entities.GetClientNetworkableFromHandle(Wearable) : nullptr;
	if (!Glove)
	{
		CClientClass* Class = nullptr;
		for (CClientClass* C = I->Client->GetAllClasses(); C; C = C->Next)
			if (IsWearableClass(C)) { Class = C; break; }

		if (!Class || !Class->CreateFn) return;

		const int Entry = Entities.GetHighestEntityIndex() + 1;
		const int Serial = 1 + std::rand() % 0xFFF;
		if (Entry <= 0 || Entry >= 0x7FF) return;

		// CBaseHandle uses 16 bits each for the entry and serial number.
		const unsigned long Handle = static_cast<unsigned long>(Entry) | (static_cast<unsigned long>(Serial) << 16);
		using CreateFn = void* (__cdecl*)(int, int);
		Networkable = reinterpret_cast<CreateFn>(Class->CreateFn)(Entry, Serial);
		if (!Networkable) return;
		Glove = FindWearable(Entities, Handle);
		if (!Glove || Entities.GetClientNetworkableFromHandle(Handle) != Networkable)
		{
			GetMemory()->Call<void>(Networkable, 1);
			return;
		}

		CreatedGloveHandle = Handle;
		Wearable = Handle;
		Created = true;
	}
	if (!Networkable) return;

	// something about the glove changed: let the game re-read it
	const int Signature = S.GloveSkin.PaintKit ^ (S.GloveSkin.Seed << 16) ^ static_cast<int>(S.GloveSkin.Wear * 100000.f);
	const bool Changed = Created || AppliedGloveHandle != Wearable || GloveAppliedDef != G->Def || GloveAppliedKit != Signature;

	if (Created) GetMemory()->Call<void>(Networkable, 6, 0);   // PreDataUpdate(DATA_UPDATE_CREATED)

	Glove->GetItemDefinitionIndex() = G->Def;
	Glove->ModelIndex() = Model;
	WriteSkin(Glove, Account, false, S.GloveSkin);
	Glove->FallbackStatTrak() = -1;
	Glove->EntityQuality() = 4;

	if (Changed)
	{
		GetMemory()->Call<void>(Networkable, 7, 0);                   // PostDataUpdate
		GetMemory()->Call<void>(Networkable, 5, Created ? 0 : 1);     // OnDataChanged
		AppliedGloveHandle = Wearable;
		GloveAppliedDef = G->Def;
		GloveAppliedKit = Signature;
	}
}

void SkinChanger::InstallSequenceProxy()
{
	ProxyTried = true;

	for (CClientClass* C = GetInterfaces()->Client->GetAllClasses(); C; C = C->Next)
	{
		if (!C->NetworkName || std::strcmp(C->NetworkName, "CBaseViewModel") != 0 || !C->Table) continue;

		for (int I = 0; I < C->Table->Count; ++I)
		{
			CRecvProp* Prop = &C->Table->Props[I];
			if (!Prop->Name || std::strcmp(Prop->Name, "m_nSequence") != 0) continue;
			if (!Prop->ProxyFn) return;

			OriginalSequenceProxy = reinterpret_cast<RecvProxyFn>(Prop->ProxyFn);
			SequenceProp = Prop;
			Prop->ProxyFn = reinterpret_cast<void*>(&SequenceProxy);
			ProxyInstalled = true;
			std::cout << "[Skins] knife animation proxy installed\n";
			return;
		}
	}

	std::cout << "[Skins] m_nSequence not found (no knife animation fix)\n";
}

void SkinChanger::OnFrameStage(int Stage)
{
	auto I = GetInterfaces();
	auto& S = GetConfig()->Skins;

	if (!I->Engine->IsInGame())
	{
		++g_ModelGeneration;   // model indices belong to one server connection
		KnifeDefinitions.clear();
		CreatedGloveHandle = InvalidGloveHandle;
		AppliedGloveHandle = InvalidGloveHandle;
		GloveAppliedKit = -1;
		return;
	}

	static bool Checked = false, NetOk = false;
	if (!Checked)
	{
		Checked = true;
		NetOk = NetVarsPresent();
	}
	if (!NetOk) return;

	if (!KnifeDefinitions.empty())
	{
		if (!S.Enabled || Stage == FRAME_NET_UPDATE_START || Stage == FRAME_NET_UPDATE_POSTDATAUPDATE_START)
			RestoreKnifeDefinitions();
		else if (Stage == FRAME_RENDER_START)
		{
			// The original render-start handler updates the view-model cache from the inventory.
			const KnifeDef* Knife = SelectedKnife();
			RestoreKnifeDefinitions(Knife && HasKnifeWeaponData(Knife->Def) ? Knife->Def : 0);
		}
	}

	if (!ProxyTried) InstallSequenceProxy();

	if (Stage == FRAME_START)
	{
		if (DumpRequested) Dump();

		// The agent list comes from the game files and used to be built only by the skins menu, so a
		// config loaded before opening it had no agent to apply. Build it here too; the first time
		// it is there with an agent picked, redo the full update so the model goes on.
		if (S.Enabled && (S.AgentT || S.AgentCT))
		{
			GameAssets::Start();
			static ULONGLONG NextAgentTry = 0;
			if (!AgentsBuilt && GameAssets::Ready() && GetTickCount64() >= NextAgentTry)
			{
				NextAgentTry = GetTickCount64() + 1500;
				BuildAgents();
			}
		}
		if (AgentsBuilt && !AgentsSeen)
		{
			AgentsSeen = true;
			if (S.Enabled && (S.AgentT || S.AgentCT)) Dirty = true;
		}

		// a change that didn't come from the menu (config load / reset, key bind) counts the same.
		// Off and staying off: nothing to redo.
		if (const std::uint32_t Now = SettingsSignature(S); Now != SettingsSeen)
		{
			SettingsSeen = Now;
			if (S.Enabled || S.Enabled != EnabledSeen) Dirty = true;
			EnabledSeen = S.Enabled;
		}

		// a change in the menu: wait for the slider to settle, then ask for a full update
		static ULONGLONG ChangedAt = 0;
		static bool Pending = false;
		if (Dirty.exchange(false))
		{
			ChangedAt = GetTickCount64();
			Pending = true;
		}
		if (Pending && GetTickCount64() - ChangedAt > 400)
		{
			Pending = false;
			ReleaseGlove();
			if (S.AutoUpdate)
			{
				ForceFullUpdate();
				// the new entities arrive a moment later; rebuild the HUD then, and once more to be safe
				HudRefreshAt[0] = GetTickCount64() + 700;
				HudRefreshAt[1] = GetTickCount64() + 2000;
			}
		}

		for (auto& RefreshAt : HudRefreshAt)
			if (RefreshAt && GetTickCount64() >= RefreshAt)
			{
				RefreshAt = 0;
				RefreshHud();
			}
	}

	if (!S.Enabled)
	{
		std::lock_guard Lock(StickerLock);
		StickerTargets.clear();
		return;
	}

	if (Stage == FRAME_NET_UPDATE_POSTDATAUPDATE_START)
	{
		Applied = true;
		ApplyWeapons();
		ApplyViewModel();
		ApplyGloves();
		ApplyAgent();
	}
	else if (Stage == FRAME_RENDER_START)
		ApplyViewModel();
}

void SkinChanger::Shutdown()
{
	if (ProxyInstalled && SequenceProp && OriginalSequenceProxy)
		SequenceProp->ProxyFn = reinterpret_cast<void*>(OriginalSequenceProxy);
	ProxyInstalled = false;

	ReleaseGlove();
	if (!KnifeDefinitions.empty() && GetInterfaces()->Engine->IsInGame()) RestoreKnifeDefinitions();
	KnifeDefinitions.clear();

	// take every skin, knife, glove and agent off: the server resends all entities as they really are
	if (Applied && GetInterfaces()->Engine->IsInGame())
	{
		ForceFullUpdate();
		Sleep(1200);   // let the new entities arrive, then rebuild the weapon HUD from them
		RefreshHud();
	}
	Applied = false;
}

// ---------------------------------------------------------------------------------------------
// agents: the list comes from the game's own files (every legacy agent model that has a preview picture)

namespace
{
	std::uint32_t Fnv(const std::string& S)
	{
		std::uint32_t H = 2166136261u;
		for (unsigned char C : S) H = (H ^ C) * 16777619u;
		return H;
	}

	// "ctm_st6_variantk" -> "ST6 K"
	std::string PrettyAgent(std::string Name)
	{
		if (Name.rfind("ctm_", 0) == 0) Name = Name.substr(4);
		else if (Name.rfind("tm_", 0) == 0) Name = Name.substr(3);

		std::string Result;
		size_t Pos = 0;
		while (Pos <= Name.size())
		{
			size_t End = Name.find('_', Pos);
			if (End == std::string::npos) End = Name.size();
			std::string Word = Name.substr(Pos, End - Pos);
			Pos = End + 1;
			if (Word.empty()) continue;

			if (Word.rfind("variant", 0) == 0 && Word.size() > 7) Word = Word.substr(7);
			else if (Word.rfind("var", 0) == 0 && Word.size() > 3 && Word.size() <= 5) Word = Word.substr(3);

			const bool HasDigit = std::any_of(Word.begin(), Word.end(), [](unsigned char C) { return std::isdigit(C); });
			if (Word.size() <= 3 || HasDigit)
				for (char& C : Word) C = static_cast<char>(std::toupper(static_cast<unsigned char>(C)));
			else
				Word[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Word[0])));

			if (!Result.empty()) Result += ' ';
			Result += Word;
		}
		return Result.empty() ? Name : Result;
	}

	// Asks the client's "modelprecache" string table to know the model. Only done when the game says the
	// model is not there; checked at each step so a different vtable layout in this build just does nothing.
	void PrecacheModel(const char* Path)
	{
		static void* Container = []() -> void*
		{
			const HMODULE Engine = GetModuleHandleA("engine.dll");
			if (!Engine) return nullptr;
			using CreateFn = void* (*)(const char*, int*);
			const auto Create = reinterpret_cast<CreateFn>(GetProcAddress(Engine, "CreateInterface"));
			return Create ? Create("VEngineClientStringTable001", nullptr) : nullptr;
		}();
		if (!Container) return;

		void* Table = GetMemory()->Call<void*>(Container, 3, "modelprecache");   // FindTable
		if (!Table) return;

		const char* Name = GetMemory()->Call<const char*>(Table, 1);              // GetTableName
		if (!Name || std::strcmp(Name, "modelprecache") != 0) return;

		GetMemory()->Call<void>(Container, 6, Table, true);                       // SetAllowClientSideAddString
		GetMemory()->Call<int>(Table, 8, false, Path, -1, static_cast<const void*>(nullptr));   // AddString
	}

	int AgentModelIndex(const std::string& Path)
	{
		static std::unordered_map<std::string, int> Cache;
		static std::unordered_set<std::string> Tried;
		static int Generation = 0;
		if (Generation != g_ModelGeneration)
		{
			Generation = g_ModelGeneration;
			Cache.clear();
			Tried.clear();
		}

		if (const auto It = Cache.find(Path); It != Cache.end()) return It->second;

		auto* Info = GetInterfaces()->ModelInfo;
		int Index = Info->GetModelIndex(Path.c_str());
		if (Index <= 0 && Tried.insert(Path).second)
		{
			PrecacheModel(Path.c_str());
			Index = Info->GetModelIndex(Path.c_str());
			if (Index <= 0) std::cout << "[Skins] agent model not available on this server: " << Path << "\n";
		}

		if (Index > 0) Cache[Path] = Index;
		return Index;
	}
}

void SkinChanger::BuildAgents()
{
	static const std::string Dir = "models/player/custom_player/legacy/";

	// the menu and the frame code may both ask: one build at a time
	static std::mutex BuildLock;
	std::lock_guard Build(BuildLock);
	if (AgentsBuilt) return;

	std::vector<Agent> Result;
	int Named = 0, Unnamed = 0;
	for (const std::string& Path : GameAssets::List(Dir, ".mdl"))
	{
		const std::string Name = Path.substr(Dir.size(), Path.size() - Dir.size() - 4);
		const bool CT = Name.rfind("ctm_", 0) == 0;
		if (!CT && Name.rfind("tm_", 0) != 0) continue;

		Agent A;
		A.Model = Path;
		A.CT = CT;
		A.Image = "resource/flash/econ/characters/customplayer_" + Name + ".png";
		if (!GameAssets::Has(A.Image)) continue;   // no preview: not a playable agent
		A.Name = Localized(("CSGO_CustomPlayer_" + Name).c_str());   // "Dragomir | Sabre"
		if (A.Name.empty())
		{
			// default models have no name in the game's text: not an agent. Only when the text could not be
			// read at all (no agent had a name) do we fall back to names made up from the model.
			++Unnamed;
			A.Name = PrettyAgent(Name);
			if (Name.find("variant") == std::string::npos && Name.find("_var") == std::string::npos) continue;
		}
		else
			++Named;
		A.Hash = static_cast<int>(Fnv(Name) & 0x7FFFFFFF);
		if (!A.Hash) A.Hash = 1;
		Result.push_back(std::move(A));
	}

	std::sort(Result.begin(), Result.end(), [](const Agent& A, const Agent& B)
	{
		return A.CT != B.CT ? A.CT < B.CT : A.Name < B.Name;
	});

	// the text may not be loaded yet (main menu): try again a few times before settling for made-up names
	static int Attempts = 0;
	if (Named == 0 && ++Attempts < 6)
		return;

	// real names found: keep only those agents
	if (Named > 0)
		Result.erase(std::remove_if(Result.begin(), Result.end(), [](const Agent& A) { return A.Name.find('|') == std::string::npos; }), Result.end());

	std::cout << "[Skins] found " << Result.size() << " agents in the game files\n";

	std::lock_guard Lock(AgentLock);
	Agents = std::move(Result);
	AgentsBuilt = true;
}

// The local player's model index is overwritten right before the game applies the server's update,
// so the player is built with the agent model. A T agent only on the T side and a CT agent only on CT.
void SkinChanger::ApplyAgent()
{
	auto& S = GetConfig()->Skins;

	CEntity* Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive()) return;

	const int Team = Local->GetTeam();
	const int Hash = Team == 2 ? S.AgentT : Team == 3 ? S.AgentCT : 0;
	if (!Hash) return;

	std::string Model;
	{
		std::lock_guard Lock(AgentLock);
		for (const Agent& A : Agents)
			if (A.Hash == Hash && A.CT == (Team == 3)) { Model = A.Model; break; }
	}
	if (Model.empty()) return;

	if (const int Index = AgentModelIndex(Model); Index > 0)
		Local->ModelIndex() = Index;
}

// ---------------------------------------------------------------------------------------------
// menu

namespace
{
	std::uint32_t RarityColor(int Rarity)
	{
		switch (Rarity)
		{
		case 1: return IM_COL32(176, 195, 217, 255);
		case 2: return IM_COL32(94, 152, 217, 255);
		case 3: return IM_COL32(75, 105, 255, 255);
		case 4: return IM_COL32(136, 71, 255, 255);
		case 5: return IM_COL32(211, 44, 230, 255);
		case 6: return IM_COL32(235, 75, 75, 255);
		case 7: return IM_COL32(228, 174, 57, 255);
		default: return 0;
		}
	}

	std::string BaseImage(const std::string& Class)
	{
		return "resource/flash/econ/weapons/base_weapons/" + Class + ".png";
	}

	constexpr ImVec2 kCard(136.f, 124.f);

	// a texture is only asked for while its card is on screen
	std::uint64_t VisibleTexture(const std::string& Path)
	{
		const ImVec2 P = ImGui::GetCursorScreenPos();
		if (Path.empty() || !ImGui::IsRectVisible(P, ImVec2(P.x + kCard.x, P.y + kCard.y))) return 0;
		return GameAssets::Texture(Path);
	}
}

std::string SkinChanger::SkinImage(const std::string& Class, const std::string& Internal)
{
	if (!GameAssets::Ready()) return {};

	const std::string Key = Class + "|" + Internal;
	if (const auto It = ImageCache.find(Key); It != ImageCache.end()) return It->second;

	static const char* Wears[] = { "_light_large", "_medium_large", "_heavy_large", "_light", "_medium", "_heavy", "_large", "" };

	std::string Found;
	for (const char* Wear : Wears)
	{
		const std::string Path = "resource/flash/econ/default_generated/" + Class + "_" + Internal + Wear + ".png";
		if (GameAssets::Has(Path)) { Found = Path; break; }
	}

	ImageCache[Key] = Found;
	return Found;
}

std::string SkinChanger::StickerImage(const StickerKitInfo& Kit)
{
	if (!GameAssets::Ready()) return {};

	const std::string Key = "sticker|" + std::to_string(Kit.Id);
	if (const auto It = ImageCache.find(Key); It != ImageCache.end()) return It->second;

	// the kit's own inventory image if it has one, else the one named after its material
	std::vector<std::string> Bases;
	if (!Kit.Image.empty()) Bases.push_back("resource/flash/" + Kit.Image);
	if (!Kit.Material.empty()) Bases.push_back("resource/flash/econ/stickers/" + Lower(Kit.Material));

	std::string Found;
	for (const std::string& Base : Bases)
	{
		for (const char* Suffix : { "_large.png", ".png" })
			if (GameAssets::Has(Base + Suffix)) { Found = Base + Suffix; break; }
		if (!Found.empty()) break;
	}

	ImageCache[Key] = Found;
	return Found;
}

// The right-hand grid while a sticker slot is being picked. Picking a card (or None) fills the slot
// and goes back to the skins.
bool SkinChanger::DrawStickerPicker(SkinEntry& Entry, int& Picking)
{
	bool Changed = false;
	static std::array<char, 64> Filter{};

	if (ImGui::Button("< Skins")) { Picking = -1; return false; }
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::Text("Sticker for slot %d", Picking + 1);

	ImGui::SetNextItemWidth(-FLT_MIN);
	ImGui::InputTextWithHint("##StickerFilter", "Search stickers: team, player, event, holo, foil, id", Filter.data(), Filter.size());

	ImGui::BeginChild("##StickerGrid", ImVec2(0.f, 0.f));
	{
		std::lock_guard Lock(KitLock);

		if (StickerKits.empty())
			ImGui::TextDisabled("No sticker list yet: join a map, or press \"Read skins from game\".");

		StickerSlot& Slot = Entry.Stickers[Picking];
		const float X2 = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
		const std::string Needle = Lower(Filter.data());

		if (UI::Card("none", kCard, Slot.Kit <= 0, 0, "None", 0, false, true))
		{
			Slot.Kit = 0;
			Changed = true;
			Picking = -1;
		}
		UI::GridNext(true, kCard.x, X2);

		char Key[24];
		for (const StickerKitInfo& Kit : StickerKits)
		{
			if (!Needle.empty() && Kit.Lower.find(Needle) == std::string::npos) continue;

			std::snprintf(Key, sizeof(Key), "s%d", Kit.Id);
			const ImVec2 P = ImGui::GetCursorScreenPos();
			const bool Visible = ImGui::IsRectVisible(P, ImVec2(P.x + kCard.x, P.y + kCard.y));
			const std::uint64_t Tex = Visible ? GameAssets::Texture(StickerImage(Kit)) : 0;

			if (UI::Card(Key, kCard, Slot.Kit == Kit.Id, Tex, Kit.Display.c_str(), RarityColor(Kit.Rarity)))
			{
				Slot.Kit = Kit.Id;
				Changed = true;
				Picking = -1;
			}
			UI::GridNext(true, kCard.x, X2);
		}
	}
	ImGui::EndChild();

	return Changed;
}

// One weapon / knife / glove: the picture and settings on the left, every skin as a card on the right.
bool SkinChanger::DrawSkinDetail(const char* Id, SkinEntry& Entry, short Def, const std::string& Class, const char* Title, bool Stickers)
{
	bool Changed = false;
	ImGui::PushID(Id);

	static std::unordered_map<std::string, std::array<char, 64>> Filters;
	auto& Filter = Filters[Id];

	// the sticker slot whose picker is open on the right, -1 = showing skins
	static std::unordered_map<std::string, int> PickingSlots;
	int& Picking = PickingSlots.try_emplace(Id, -1).first->second;
	if (!Stickers) Picking = -1;

	const float PanelHeight = (std::max)(300.f, ImGui::GetContentRegionAvail().y - 8.f);   // follows the window size
	constexpr float LeftWidth = 252.f;

	// ---- left: what is picked, wear, seed, StatTrak, souvenir
	ImGui::BeginChild("##Settings", ImVec2(LeftWidth, PanelHeight));
	{
		std::string Name = "Stock";
		std::string Image = BaseImage(Class);
		int Rarity = 0;
		if (Entry.PaintKit > 0)
		{
			std::lock_guard Lock(KitLock);
			if (const auto It = KitIndex.find(Entry.PaintKit); It != KitIndex.end())
			{
				const SkinKit& Kit = Kits[It->second];
				Name = Kit.Display;
				Rarity = Kit.Rarity;
				Image = SkinImage(Class, Lower(Kit.Internal));
			}
			else
			{
				Name = "Paint kit " + std::to_string(Entry.PaintKit);
				Image.clear();
			}
		}

		ImGui::TextDisabled("%s", Title);
		UI::Options("Finish", [&]
		{
			Changed |= ImGui::SliderFloat("Wear", &Entry.Wear, 0.f, 1.f, "%.4f");
			ImGui::SetItemTooltip("0 = factory new, 0.07 minimal wear, 0.15 field-tested, 0.38 well-worn, 0.45+ battle-scarred");
			static const struct { const char* Name; float Wear; } Presets[] =
				{ { "FN", 0.001f }, { "MW", 0.10f }, { "FT", 0.25f }, { "WW", 0.41f }, { "BS", 0.60f } };
			for (int I = 0; I < IM_ARRAYSIZE(Presets); ++I)
			{
				if (I) ImGui::SameLine(0.f, 6.f);
				if (ImGui::Button(Presets[I].Name, ImVec2(41.f, 26.f)))
				{
					Entry.Wear = Presets[I].Wear;
					Changed = true;
				}
			}
			Changed |= ImGui::InputInt("Pattern seed", &Entry.Seed);
		});
		Entry.Seed = std::clamp(Entry.Seed, 0, 1000);
		UI::Card("##Picked", ImVec2(LeftWidth, 186.f), true, VisibleTexture(Image), Name.c_str(), RarityColor(Rarity));

		Changed |= UI::Toggle("StatTrak", &Entry.StatTrak);
		if (Entry.StatTrak && Entry.Souvenir)
		{
			Entry.Souvenir = false;
			Changed = true;
		}
		UI::Options("StatTrak", [&]
		{
			Changed |= ImGui::InputInt("Count", &Entry.StatTrakCount, 1, 100);
			static const char* Modes[] = { "Static", "Counts up every kill" };
			ImGui::Combo("Mode", &Entry.StatTrakMode, Modes, IM_ARRAYSIZE(Modes));
			ImGui::SetItemTooltip("Static: the number stays as you typed it.\nCounts up: it goes up by one for each kill you get with this weapon (knife kills count for the knife).\nThe weapons are rebuilt a moment after each kill so the new number shows (needs Auto update).");
		});
		if (Entry.StatTrak) Entry.StatTrakCount = std::clamp(Entry.StatTrakCount, 0, 999999);

		if (UI::Toggle("Souvenir", &Entry.Souvenir))
		{
			if (Entry.Souvenir) Entry.StatTrak = false;
			Changed = true;
		}

		if (Stickers)
		{
			UI::Section("Stickers");

			for (int I = 0; I < MaxStickers; ++I)
			{
				StickerSlot& St = Entry.Stickers[I];
				std::string Label = std::to_string(I + 1) + "   ";
				if (St.Kit > 0)
				{
					std::lock_guard Lock(KitLock);
					const auto It = StickerIndex.find(St.Kit);
					Label += It != StickerIndex.end() ? StickerKits[It->second].Display : "Sticker " + std::to_string(St.Kit);
				}
				else Label += "empty";

				ImGui::PushID(I);
				const bool Open = Picking == I;
				if (Open) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(UI::Accent.x, UI::Accent.y, UI::Accent.z, 0.45f));
				const float ButtonSpace = 2.f * (UI::GearSize + ImGui::GetStyle().ItemSpacing.x);
				if (ImGui::Button((Label + "###slot").c_str(), ImVec2(St.Kit > 0 ? -ButtonSpace : -FLT_MIN, UI::GearSize)))
					Picking = Open ? -1 : I;
				if (Open) ImGui::PopStyleColor();
				ImGui::SetItemTooltip("%s", Label.c_str());

				if (St.Kit > 0)
				{
					ImGui::SameLine();
					if (ImGui::Button("x", ImVec2(UI::GearSize, UI::GearSize)))
					{
						St = StickerSlot{};
						Changed = true;
					}
					ImGui::SetItemTooltip("Remove this sticker");
					if (St.Kit > 0)
						UI::Options("Sticker", [&]
						{
							Changed |= ImGui::SliderFloat("Scrape", &St.Wear, 0.f, 1.f, "%.2f");
							Changed |= ImGui::SliderFloat("Rotation", &St.Rotation, -180.f, 180.f, "%.0f deg");
							Changed |= ImGui::SliderFloat("Scale", &St.Scale, 0.5f, 2.f, "%.2f");
						});
				}
				ImGui::PopID();
			}

			ImGui::TextDisabled("Click a slot to pick its sticker.\nSlots the weapon doesn't have are ignored.");
		}
	}
	ImGui::EndChild();

	ImGui::SameLine();

	// ---- right: search and the cards
	ImGui::BeginChild("##Skins", ImVec2(0.f, PanelHeight));
	if (Picking >= 0)
		Changed |= DrawStickerPicker(Entry, Picking);
	else
	{
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint("##Filter", "Search skins by name or id", Filter.data(), Filter.size());

		ImGui::BeginChild("##Grid", ImVec2(0.f, 0.f));
		{
			std::lock_guard Lock(KitLock);

			const float X2 = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
			const std::string Needle = Lower(Filter.data());
			const auto Allowed = KitsPerDef.find(Def);
			const bool Restrict = !GetConfig()->Skins.AllFinishes && Allowed != KitsPerDef.end();

			if (UI::Card("stock", kCard, Entry.PaintKit <= 0, VisibleTexture(BaseImage(Class)), "Stock"))
			{
				Entry.PaintKit = 0;
				Changed = true;
			}
			UI::GridNext(true, kCard.x, X2);

			char Key[24];
			for (const SkinKit& Kit : Kits)
			{
				if (Restrict && !std::binary_search(Allowed->second.begin(), Allowed->second.end(), Kit.Id)) continue;
				if (!Needle.empty() && Kit.Lower.find(Needle) == std::string::npos) continue;

				std::snprintf(Key, sizeof(Key), "k%d", Kit.Id);
				const ImVec2 P = ImGui::GetCursorScreenPos();
				const bool Visible = ImGui::IsRectVisible(P, ImVec2(P.x + kCard.x, P.y + kCard.y));

				std::uint64_t Tex = 0;
				if (Visible) Tex = GameAssets::Texture(SkinImage(Class, Lower(Kit.Internal)));

				if (UI::Card(Key, kCard, Entry.PaintKit == Kit.Id, Tex, Kit.Display.c_str(), RarityColor(Kit.Rarity)))
				{
					Entry.PaintKit = Kit.Id;
					Changed = true;
				}
				UI::GridNext(true, kCard.x, X2);
			}
		}
		ImGui::EndChild();
	}
	ImGui::EndChild();

	ImGui::PopID();
	return Changed;
}

void SkinChanger::DrawMenu()
{
	auto& S = GetConfig()->Skins;

	GameAssets::Start();
	{
		static ULONGLONG NextTry = 0;
		if (!AgentsBuilt && GameAssets::Ready() && GetTickCount64() >= NextTry)
		{
			BuildAgents();
			NextTry = GetTickCount64() + 1500;
		}
	}

	if (UI::Toggle("Enable skin changer", &S.Enabled)) MarkDirty();
	UI::Options("Skin changer", [&]
	{
		UI::Toggle("Auto update", &S.AutoUpdate);
		ImGui::SetItemTooltip("Asks the server to resend everything when you change something, so it shows right away.");
		UI::Toggle("All finishes on all weapons", &S.AllFinishes);
		ImGui::SetItemTooltip("Lists every skin for every weapon, not only the ones the weapon really has.");
	});

	{
		std::lock_guard Lock(KitLock);
		if (!Kits.empty())
			ImGui::TextDisabled("%d skins read from the game", static_cast<int>(Kits.size()));
		else if (DumpFailed)
			ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f), "Could not read the skins (see the console)");
		else
			ImGui::TextDisabled("Skins are read when you are in a match");
	}
	ImGui::SameLine();
	if (GameAssets::Failed())
		ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f), "  Could not read the game files, no previews");
	else if (!GameAssets::Ready())
		ImGui::TextDisabled("  reading the game files for previews...");

	if (ImGui::Button("Read skins from game")) RequestDump();
	ImGui::SameLine();
	if (ImGui::Button("Apply now")) MarkDirty();
	ImGui::Spacing();

	static int Category = 0;
	static int WeaponOpen = -1;
	static bool KnifeOpen = false, GloveOpen = false;

	static const char* Names[] = { "Weapons", "Knives", "Gloves", "Agents" };
	for (int I = 0; I < 4; ++I)
	{
		if (I) ImGui::SameLine();
		if (UI::Pill(Names[I], Category == I)) Category = I;
	}
	ImGui::Spacing();

	const float X2 = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;

	// ---- weapons: pick one, then its skins
	if (Category == 0)
	{
		if (WeaponOpen < 0)
		{
			for (int I = 0; I < kWeaponCount; ++I)
			{
				const SkinEntry& Entry = S.Weapons[I];
				std::string Image = BaseImage(kWeapons[I].Class);
				std::uint32_t Rarity = 0;
				if (Entry.PaintKit > 0)
				{
					std::lock_guard Lock(KitLock);
					if (const auto It = KitIndex.find(Entry.PaintKit); It != KitIndex.end())
					{
						const std::string Skin = SkinImage(kWeapons[I].Class, Lower(Kits[It->second].Internal));
						if (!Skin.empty()) Image = Skin;
						Rarity = RarityColor(Kits[It->second].Rarity);
					}
				}

				if (UI::Card(kWeapons[I].Name, kCard, false, VisibleTexture(Image), kWeapons[I].Name, Rarity, Entry.PaintKit > 0))
					WeaponOpen = I;
				UI::GridNext(I + 1 < kWeaponCount, kCard.x, X2);
			}
		}
		else
		{
			if (ImGui::Button("< Back")) WeaponOpen = -1;
			else if (DrawSkinDetail("weapon", S.Weapons[WeaponOpen], kWeapons[WeaponOpen].Def, kWeapons[WeaponOpen].Class, kWeapons[WeaponOpen].Name, true))
				MarkDirty();
		}
	}

	// ---- knives: pick the model, then its skins
	if (Category == 1)
	{
		if (!KnifeOpen)
		{
			if (UI::Card("keep", kCard, S.Knife == 0, VisibleTexture(BaseImage("weapon_knife")), "Keep my knife", 0, S.KnifeSkin.PaintKit > 0 && S.Knife == 0))
			{
				S.Knife = 0;
				KnifeOpen = true;
				MarkDirty();
			}
			UI::GridNext(true, kCard.x, X2);

			for (int I = 0; I < kKnifeCount; ++I)
			{
				const std::string Class = std::string("weapon_") + kKnives[I].Event;
				if (UI::Card(kKnives[I].Name, kCard, S.Knife == I + 1, VisibleTexture(BaseImage(Class)), kKnives[I].Name, 0, S.Knife == I + 1 && S.KnifeSkin.PaintKit > 0))
				{
					S.Knife = I + 1;
					KnifeOpen = true;
					MarkDirty();
				}
				UI::GridNext(I + 1 < kKnifeCount, kCard.x, X2);
			}
			ImGui::NewLine();
			ImGui::TextDisabled("Animations are mapped onto the new model. The server has to have the knife model loaded.");
		}
		else
		{
			const bool Known = S.Knife > 0 && S.Knife <= kKnifeCount;
			const char* Title = Known ? kKnives[S.Knife - 1].Name : "Keep my knife (previews show a Karambit)";
			const std::string Class = Known ? std::string("weapon_") + kKnives[S.Knife - 1].Event : "weapon_knife_karambit";
			const short Def = Known ? kKnives[S.Knife - 1].Def : static_cast<short>(507);

			if (ImGui::Button("< Back")) KnifeOpen = false;
			else if (DrawSkinDetail("knife", S.KnifeSkin, Def, Class, Title))
				MarkDirty();
		}
	}

	// ---- gloves
	if (Category == 2)
	{
		if (!GloveOpen)
		{
			if (UI::Card("off", kCard, S.GloveModel == 0, 0, "Off", 0, false, true))
			{
				S.GloveModel = 0;
				MarkDirty();
			}
			UI::GridNext(true, kCard.x, X2);

			for (int I = 0; I < kGloveCount; ++I)
			{
				// the model card shows the first finish the gloves have
				static std::unordered_map<int, std::string> Cover;
				std::string& Image = Cover[kGloves[I].Def];
				if (Image.empty() && GameAssets::Ready())
				{
					std::lock_guard Lock(KitLock);
					if (const auto It = KitsPerDef.find(kGloves[I].Def); It != KitsPerDef.end())
						for (int Id : It->second)
							if (const auto Kit = KitIndex.find(Id); Kit != KitIndex.end())
								if (Image = SkinImage(kGloves[I].Class, Lower(Kits[Kit->second].Internal)); !Image.empty()) break;
				}

				if (UI::Card(kGloves[I].Name, kCard, S.GloveModel == I + 1, VisibleTexture(Image), kGloves[I].Name, 0, S.GloveModel == I + 1 && S.GloveSkin.PaintKit > 0))
				{
					S.GloveModel = I + 1;
					GloveOpen = true;
					MarkDirty();
				}
				UI::GridNext(I + 1 < kGloveCount, kCard.x, X2);
			}
		}
		else
		{
			const bool Known = S.GloveModel > 0 && S.GloveModel <= kGloveCount;
			if (!Known) GloveOpen = false;
			else
			{
				if (ImGui::Button("< Back")) GloveOpen = false;
				else if (DrawSkinDetail("glove", S.GloveSkin, kGloves[S.GloveModel - 1].Def, kGloves[S.GloveModel - 1].Class, kGloves[S.GloveModel - 1].Name))
					MarkDirty();
			}
		}
	}

	// ---- agents
	if (Category == 3)
	{
		if (!GameAssets::Ready())
			ImGui::TextDisabled("Reading the game files...");
		else
		{
			std::lock_guard Lock(AgentLock);
			if (Agents.empty()) ImGui::TextDisabled("No agent models found in the game files.");

			for (int Side = 0; Side < 2; ++Side)
			{
				int& Selected = Side ? S.AgentCT : S.AgentT;
				UI::Section(Side ? "Counter-Terrorists" : "Terrorists");

				if (UI::Card(Side ? "defaultct" : "defaultt", kCard, Selected == 0, 0, "Default", 0, false, true))
				{
					Selected = 0;
					MarkDirty();
				}

				for (const Agent& A : Agents)
				{
					if (A.CT != (Side == 1)) continue;
					UI::GridNext(true, kCard.x, X2);
					if (UI::Card(A.Model.c_str(), kCard, Selected == A.Hash, VisibleTexture(A.Image), A.Name.c_str()))
					{
						Selected = A.Hash;
						MarkDirty();
					}
				}
				ImGui::NewLine();
			}
			ImGui::TextDisabled("Applies when you spawn. The server has to have the agent model loaded.");
		}
	}
}
