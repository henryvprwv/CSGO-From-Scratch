#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class IGameEvent;

// Client-side skin changer: weapon skins (StatTrak / souvenir), knife models with their animations
// and gloves. Skins are read out of the running game's item schema, not from a built-in list.
//
// How it works (all layout facts checked against a running csgo.exe, see SKINCHANGER_NOTES.md):
//   - CEconItemSystem (found through the ItemSystem() accessor) holds the paint kit map (key = id,
//     value = CPaintKit*) and the alternate icon map, whose keys (def << 16) + (paint << 2) + wear
//     say which finishes exist on which weapon. Names come from the localize table.
//   - at FRAME_NET_UPDATE_POSTDATAUPDATE_START, right before the game runs PostDataUpdate on what the
//     server sent, the econ fields of the local weapons are overwritten (m_iItemIDHigh = -1 makes the
//     client use the fallback paint kit / seed / wear / StatTrak fields)
//   - changes are applied by asking the server for a full update (ClientState delta tick = -1), so the
//     weapons are rebuilt from scratch with the new fields
//   - knife models and animations can be swapped independently of the economy definition. An economy
//     override requires live weapon data and is restored before the game receives another network update.
//     The viewmodel's m_nSequence proxy maps the default knife animations onto the new knife's
//   - stickers: IEconItemInterface::GetStickerAttributeBySlotIndexFloat / Int (vtable 4 / 5, see
//     game/shared/econ/econ_item_interface.h) are hooked. CEconItemView::GenerateStickerMaterials asks
//     them for each slot's sticker id, wear, scale and rotation; for our weapons they answer from the
//     config. The sticker list is the schema's m_mapStickerKits, read like the paint kits.
//   - any change to the skin settings (menu, config load, reset, key bind) is noticed by comparing a
//     hash of them every frame, and applied like a menu change
struct SkinKit
{
	int Id = 0;
	int Rarity = 0;
	std::string Internal;   // "cu_awp_asimov"
	std::string Display;    // localized name
	std::string Lower;      // lower case "display internal id" for the search box
};

struct StickerKitInfo
{
	int Id = 0;
	int Rarity = 0;
	std::string Display;    // localized "Sticker | ..." name
	std::string Image;      // "econ/stickers/..." inventory image, without extension (most kits have none)
	std::string Material;   // "cologne2014/navi": the picture is econ/stickers/<this>.png
	std::string Lower;      // for the search box
};

struct Agent
{
	std::string Model;   // "models/player/custom_player/legacy/tm_phoenix_variantg.mdl"
	std::string Image;   // preview inside the game's files
	std::string Name;
	bool CT = false;
	int Hash = 0;        // what the config stores
};

class SkinChanger
{
public:
	void OnFrameStage(int Stage);   // FrameStageNotify hook, before the game's handler
	void Shutdown();                // put the m_nSequence proxy back, drop our glove
	void DrawMenu();                // the "Skins" tab

	void OnGameEvent(IGameEvent* Event);   // FireEventClientSide hook: kill feed icon

	void MarkDirty() { Dirty = true; }
	void RequestDump() { DumpRequested = true; }

private:
	void Dump();
	void DumpStickers(std::uint8_t* System);
	void InstallStickerHooks(void* EconItem);
	void ForceFullUpdate();
	void ApplyWeapons();
	void RestoreKnifeDefinitions(short KeepDefinition = 0);
	void ApplyViewModel();
	void ApplyGloves();
	void ApplyAgent();
	void BuildAgents();
	void ReleaseGlove();
	void InstallSequenceProxy();
	void RefreshHud();

	bool DrawSkinDetail(const char* Id, struct SkinEntry& Entry, short Def, const std::string& Class, const char* Title, bool Stickers = false);
	bool DrawStickerPicker(struct SkinEntry& Entry, int& Picking);
	std::string StickerImage(const StickerKitInfo& Kit);
	std::string SkinImage(const std::string& Class, const std::string& Internal);

	std::mutex KitLock;
	std::vector<SkinKit> Kits;                                  // sorted by display name
	std::unordered_map<int, size_t> KitIndex;                   // id -> index into Kits
	std::unordered_map<int, std::vector<int>> KitsPerDef;       // def index -> kit ids it has icons for
	std::vector<StickerKitInfo> StickerKits;                    // sorted by display name (KitLock)
	std::unordered_map<int, size_t> StickerIndex;               // id -> index into StickerKits

	std::uint32_t SettingsSeen = 0;   // hash of the skin settings last frame, 0 = not looked yet
	bool EnabledSeen = false;

	std::atomic<bool> Dirty = false;
	std::atomic<bool> DumpRequested = true;   // dump on the first frame in game
	bool Dumped = false;
	int DumpFailed = 0;
	std::uint64_t HudRefreshAt[2] = {};   // GetTickCount64 times, 0 = nothing scheduled
	std::uint32_t WeaponSignature = 0;
	struct KnifeDefinitionOverride { short Original; short Replacement; };
	std::unordered_map<unsigned long, KnifeDefinitionOverride> KnifeDefinitions;

	static constexpr unsigned long InvalidGloveHandle = 0xfffffffful;
	unsigned long CreatedGloveHandle = InvalidGloveHandle;
	unsigned long AppliedGloveHandle = InvalidGloveHandle;
	short GloveAppliedDef = 0;
	int GloveAppliedKit = -1;

	std::mutex AgentLock;
	std::vector<Agent> Agents;           // dumped from the game's files, sorted by name
	std::atomic<bool> AgentsBuilt = false;   // built from the menu and from the frame code
	bool AgentsSeen = false;   // the frame code saw the list built (applies a picked agent once)
	std::unordered_map<std::string, std::string> ImageCache;   // "class|kit" -> image path in the game's files

	bool Applied = false;   // we changed something in the game: Shutdown has to undo it

	bool ProxyInstalled = false;
	bool ProxyTried = false;
};

SkinChanger* GetSkinChanger();

// IGameEventManager2::FireEventClientSide (9)
using FireEventClientSideFn = bool(__thiscall*)(void*, IGameEvent*);
inline FireEventClientSideFn FireEventClientSideOriginal = nullptr;
bool __fastcall FireEventClientSideHook(void* This, void* Edx, IGameEvent* Event);
