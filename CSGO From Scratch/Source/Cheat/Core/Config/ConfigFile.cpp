#include "ConfigFile.h"
#include "Config.h"
#include "Keybinds.h"

#include <Windows.h>
#include <shlobj.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>
#include <unordered_map>

namespace fs = std::filesystem;

namespace
{
	// Calls V(key, field) for every setting. Add new options here to have them saved.
	template <class Visitor>
	void VisitAll(Config& C, Visitor&& V)
	{
		V("Aim.TriggerBot.Enabled", C.Aim.TriggerBot.Enabled);
		V("Aim.TriggerBot.Bind", C.Aim.TriggerBot.Bind);
		V("Aim.TriggerBot.AutoStop", C.Aim.TriggerBot.AutoStop);
		V("Aim.TriggerBot.AutoScope", C.Aim.TriggerBot.AutoScope);
		V("Aim.RecoilControl", C.Aim.RecoilControl);
		V("Aim.Backtrack.Enabled", C.Aim.Backtrack.Enabled);
		V("Aim.Backtrack.Bind", C.Aim.Backtrack.Bind);
		V("Aim.Backtrack.MaxTime", C.Aim.Backtrack.MaxTime);
		V("Aim.Backtrack.Draw", C.Aim.Backtrack.Draw);
		V("Aim.Backtrack.Color", C.Aim.Backtrack.Color);

		V("Aim.Rage.Enabled", C.Aim.Rage.Enabled);
		V("Aim.Rage.Bind", C.Aim.Rage.Bind);
		V("Aim.Rage.Silent", C.Aim.Rage.Silent);
		V("Aim.Rage.AutoFire", C.Aim.Rage.AutoFire);
		V("Aim.Rage.Head", C.Aim.Rage.Head);
		V("Aim.Rage.Chest", C.Aim.Rage.Chest);
		V("Aim.Rage.Stomach", C.Aim.Rage.Stomach);
		V("Aim.Rage.Arms", C.Aim.Rage.Arms);
		V("Aim.Rage.Legs", C.Aim.Rage.Legs);
		V("Aim.Rage.Feet", C.Aim.Rage.Feet);
		V("Aim.Rage.HeadScale", C.Aim.Rage.HeadScale);
		V("Aim.Rage.BodyScale", C.Aim.Rage.BodyScale);
		V("Aim.Rage.AutoWall", C.Aim.Rage.AutoWall);
		V("Aim.Rage.MinDamage", C.Aim.Rage.MinDamage);
		V("Aim.Rage.MinDamageWall", C.Aim.Rage.MinDamageWall);
		V("Aim.Rage.LethalOverride", C.Aim.Rage.LethalOverride);
		V("Aim.Rage.PreferBody", C.Aim.Rage.PreferBody);
		V("Aim.Rage.HitChance", C.Aim.Rage.HitChance);
		V("Aim.Rage.HitChanceSamples", C.Aim.Rage.HitChanceSamples);
		V("Aim.Rage.HitChanceDamage", C.Aim.Rage.HitChanceDamage);
		V("Aim.Rage.ShotLog", C.Aim.Rage.ShotLog);
		V("Aim.Rage.ConsoleOnlyLogs", C.Aim.Rage.ConsoleOnlyLogs);
		V("Aim.Rage.ShowPoints", C.Aim.Rage.ShowPoints);
		V("Aim.Rage.ShowAim", C.Aim.Rage.ShowAim);
		V("Aim.Rage.ScopeAhead", C.Aim.Rage.ScopeAhead);
		V("Aim.Rage.PointColor", C.Aim.Rage.PointColor);
		V("Aim.Rage.AutoStop", C.Aim.Rage.AutoStop);
		V("Aim.Rage.AutoStopMode", C.Aim.Rage.AutoStopMode);
		V("Aim.Rage.SlowWalkSpeed", C.Aim.Rage.SlowWalkSpeed);
		V("Aim.Rage.AirAutoStop", C.Aim.Rage.AirAutoStop);
		V("Aim.Rage.AutoScope", C.Aim.Rage.AutoScope);
		V("Aim.Rage.Target", C.Aim.Rage.Target);

		V("AntiAim.Enabled", C.AntiAim.Enabled);
		V("AntiAim.Bind", C.AntiAim.Bind);
		V("AntiAim.ManualLeft", C.AntiAim.ManualLeft);
		V("AntiAim.ManualRight", C.AntiAim.ManualRight);
		V("AntiAim.ManualBack", C.AntiAim.ManualBack);
		V("AntiAim.Pitch", C.AntiAim.Pitch);
		V("AntiAim.YawBase", C.AntiAim.YawBase);
		V("AntiAim.Yaw", C.AntiAim.Yaw);
		V("AntiAim.YawOffset", C.AntiAim.YawOffset);
		V("AntiAim.JitterRange", C.AntiAim.JitterRange);
		V("AntiAim.JitterPattern", C.AntiAim.JitterPattern);
		V("AntiAim.JitterInterval", C.AntiAim.JitterInterval);
		V("AntiAim.SpinSpeed", C.AntiAim.SpinSpeed);

		V("FakeLag.Enabled", C.FakeLag.Enabled);
		V("FakeLag.Bind", C.FakeLag.Bind);
		V("FakeLag.Mode", C.FakeLag.Mode);
		V("FakeLag.Choke", C.FakeLag.Choke);
		V("FakeLag.Trigger", C.FakeLag.Trigger);
		V("FakeLag.SendOnAttack", C.FakeLag.SendOnAttack);

		V("FakeDuck.Enabled", C.FakeDuck.Enabled);
		V("FakeDuck.Bind", C.FakeDuck.Bind);
		V("FakeDuck.FixView", C.FakeDuck.FixView);
		V("FakeDuck.ShootAtTop", C.FakeDuck.ShootAtTop);

		V("QuickPeek.Enabled", C.QuickPeek.Enabled);
		V("QuickPeek.Bind", C.QuickPeek.Bind);
		V("QuickPeek.ReturnOnRelease", C.QuickPeek.ReturnOnRelease);
		V("QuickPeek.Draw", C.QuickPeek.Draw);
		V("QuickPeek.Color", C.QuickPeek.Color);

		V("Thirdperson.Enabled", C.Thirdperson.Enabled);
		V("Thirdperson.Bind", C.Thirdperson.Bind);
		V("Thirdperson.Distance", C.Thirdperson.Distance);

		V("Movement.BunnyHop", C.Movement.BunnyHop);
		V("Movement.EdgeJump", C.Movement.EdgeJump);
		V("Movement.FastLadder", C.Movement.FastLadder);
		V("Movement.LadderBounce", C.Movement.LadderBounce);
		V("Movement.QuickStop", C.Movement.QuickStop);
		V("Movement.InfiniteDuck", C.Movement.InfiniteDuck);
		V("Movement.AutoStrafe", C.Movement.AutoStrafe);
		V("Movement.StrafeStopOnShift", C.Movement.StrafeStopOnShift);
		V("Movement.BunnyHopBind", C.Movement.BunnyHopBind);
		V("Movement.EdgeJumpBind", C.Movement.EdgeJumpBind);
		V("Movement.FastLadderBind", C.Movement.FastLadderBind);
		V("Movement.LadderBounceBind", C.Movement.LadderBounceBind);
		V("Movement.QuickStopBind", C.Movement.QuickStopBind);
		V("Movement.InfiniteDuckBind", C.Movement.InfiniteDuckBind);
		V("Movement.AutoStrafeBind", C.Movement.AutoStrafeBind);

		V("ESP.Enabled", C.ESP.Enabled);
		V("ESP.Bind", C.ESP.Bind);
		V("ESP.Teammates", C.ESP.Teammates);
		V("ESP.Box", C.ESP.Box);
		V("ESP.HealthBar", C.ESP.HealthBar);
		V("ESP.Snaplines", C.ESP.Snaplines);
		V("ESP.BoxColor", C.ESP.BoxColor);
		V("ESP.SnaplineColor", C.ESP.SnaplineColor);
		V("ESP.WeaponIcon", C.ESP.WeaponIcon);
		V("ESP.WeaponIconColor", C.ESP.WeaponIconColor);
		V("ESP.BombCarrier", C.ESP.BombCarrier);
		V("ESP.Bomb.Enabled", C.ESP.Bomb.Enabled);
		V("ESP.Bomb.Bind", C.ESP.Bomb.Bind);
		V("ESP.Bomb.Timer", C.ESP.Bomb.Timer);
		V("ESP.Bomb.Damage", C.ESP.Bomb.Damage);
		V("ESP.Bomb.Color", C.ESP.Bomb.Color);
		V("ESP.DroppedGear.Enabled", C.ESP.DroppedGear.Enabled);
		V("ESP.DroppedGear.Bind", C.ESP.DroppedGear.Bind);
		V("ESP.DroppedGear.Range", C.ESP.DroppedGear.Range);
		V("ESP.DroppedGear.LabelLimit", C.ESP.DroppedGear.LabelLimit);
		V("ESP.DroppedGear.Color", C.ESP.DroppedGear.Color);

		V("FovChanger.Enabled", C.FovChanger.Enabled);
		V("FovChanger.Bind", C.FovChanger.Bind);
		V("FovChanger.Fov", C.FovChanger.Fov);
		V("FovChanger.IgnoreScoped", C.FovChanger.IgnoreScoped);
		V("FovChanger.OverrideZoom", C.FovChanger.OverrideZoom);
		V("FovChanger.ZoomScale1", C.FovChanger.ZoomScale1);
		V("FovChanger.ZoomScale2", C.FovChanger.ZoomScale2);

		V("Glow.Enabled", C.Glow.Enabled);
		V("Glow.Bind", C.Glow.Bind);
		V("Glow.Teammates", C.Glow.Teammates);
		V("Glow.Style", C.Glow.Style);
		V("Glow.OnlyBehindWalls", C.Glow.OnlyBehindWalls);
		V("Glow.Color", C.Glow.Color);
		V("Glow.TeamColor", C.Glow.TeamColor);

		V("Chams.Enabled", C.Chams.Enabled);
		V("Chams.Bind", C.Chams.Bind);
		V("Chams.Teammates", C.Chams.Teammates);
		auto Layer = [&](const std::string& Prefix, Config::ChamsLayer& L)
		{
			V(Prefix + ".Enabled", L.Enabled);
			V(Prefix + ".Material", L.Material);
			V(Prefix + ".Color", L.Color);
			V(Prefix + ".Wireframe", L.Wireframe);
		};
		Layer("Chams.Hidden", C.Chams.Hidden);
		Layer("Chams.Visible", C.Chams.Visible);
		Layer("Chams.Overlay", C.Chams.Overlay);

		V("Misc.KillHealthShotEffect", C.Misc.KillHealthShotEffect);
		V("Misc.Sounds", C.Misc.Sounds);
		V("Misc.WorldHitMarker", C.Misc.WorldHitMarker);
		V("Misc.ScreenHitMarker", C.Misc.ScreenHitMarker);
		V("Misc.HitSound", C.Misc.HitSound);
		V("Misc.KillSound", C.Misc.KillSound);
		V("Misc.HitSoundChoice", C.Misc.HitSoundChoice);
		V("Misc.KillSoundChoice", C.Misc.KillSoundChoice);
		V("Misc.AutoDefuse", C.Misc.AutoDefuse);
		V("Misc.AutoDefuseBind", C.Misc.AutoDefuseBind);
		V("Misc.DefuseOnlyInTime", C.Misc.DefuseOnlyInTime);
		V("Misc.BulletTracers", C.Misc.BulletTracers);
		V("Misc.AutoBuy", C.Misc.AutoBuy);
		V("Misc.BuyPrimary", C.Misc.BuyPrimary);
		V("Misc.BuySecondary", C.Misc.BuySecondary);
		V("Misc.BuyArmor", C.Misc.BuyArmor);
		V("Misc.BuyDefuser", C.Misc.BuyDefuser);
		V("Misc.BuyTaser", C.Misc.BuyTaser);
		V("Misc.BuyHE", C.Misc.BuyHE);
		V("Misc.BuyMolotov", C.Misc.BuyMolotov);
		V("Misc.BuySmoke", C.Misc.BuySmoke);
		V("Misc.BuyFlash", C.Misc.BuyFlash);
		V("Misc.BulletTracersBind", C.Misc.BulletTracersBind);
		V("Misc.TracerHitsOnly", C.Misc.TracerHitsOnly);
		V("Misc.TracerColor", C.Misc.TracerColor);

		V("Removals.Flash", C.Removals.Flash);
		V("Removals.Smoke", C.Removals.Smoke);
		V("Removals.Scope", C.Removals.Scope);
		V("Removals.ScopeLines", C.Removals.ScopeLines);
		V("Removals.ScopeLineColor", C.Removals.ScopeLineColor);
		V("Removals.VisualRecoil", C.Removals.VisualRecoil);
		V("Removals.FlashBind", C.Removals.FlashBind);
		V("Removals.SmokeBind", C.Removals.SmokeBind);
		V("Removals.ScopeBind", C.Removals.ScopeBind);
		V("Removals.VisualRecoilBind", C.Removals.VisualRecoilBind);

		V("World.Enabled", C.World.Enabled);
		V("World.Bind", C.World.Bind);
		V("World.Night", C.World.Night);
		V("World.NightAmount", C.World.NightAmount);
		V("World.Tint", C.World.Tint);
		V("World.TintColor", C.World.TintColor);
		V("World.Sky", C.World.Sky);
		V("World.SkyColor", C.World.SkyColor);
		V("World.TintReplacementSkybox", C.World.TintReplacementSkybox);
		V("World.SkyboxName", C.World.SkyboxName);
		V("World.Props", C.World.Props);
		V("World.PropAlpha", C.World.PropAlpha);
		V("World.WallAlpha", C.World.WallAlpha);
		V("Weather.Enabled", C.Weather.Enabled);
		V("Weather.Bind", C.Weather.Bind);
		V("Weather.Type", C.Weather.Type);
		V("Weather.Density", C.Weather.Density);
		V("Weather.LightningFrequency", C.Weather.LightningFrequency);
		V("Weather.LightningOnKill", C.Weather.LightningOnKill);
		V("Weather.Volume", C.Weather.Volume);

		V("Skins.Enabled", C.Skins.Enabled);
		V("Skins.AllFinishes", C.Skins.AllFinishes);
		V("Skins.AutoUpdate", C.Skins.AutoUpdate);
		V("Skins.Knife", C.Skins.Knife);
		V("Skins.GloveModel", C.Skins.GloveModel);
		V("Skins.AgentT", C.Skins.AgentT);
		V("Skins.AgentCT", C.Skins.AgentCT);
		auto Skin = [&](const std::string& Prefix, SkinEntry& S)
		{
			V(Prefix + ".PaintKit", S.PaintKit);
			V(Prefix + ".Wear", S.Wear);
			V(Prefix + ".Seed", S.Seed);
			V(Prefix + ".StatTrak", S.StatTrak);
			V(Prefix + ".StatTrakCount", S.StatTrakCount);
			V(Prefix + ".StatTrakMode", S.StatTrakMode);
			V(Prefix + ".Souvenir", S.Souvenir);
			V(Prefix + ".Stickers", S.Stickers);
		};
		Skin("Skins.KnifeSkin", C.Skins.KnifeSkin);
		Skin("Skins.GloveSkin", C.Skins.GloveSkin);
		for (int I = 0; I < 64; ++I)
			Skin("Skins.Weapon" + std::to_string(I), C.Skins.Weapons[I]);

		auto& N = C.NadePred;
		V("NadePred.Enabled", N.Enabled);
		V("NadePred.Bind", N.Bind);
		V("NadePred.KeepAfterThrow", N.KeepAfterThrow);
		V("NadePred.TrailDelay", N.TrailDelay);
		V("NadePred.ShowBounces", N.ShowBounces);
		V("NadePred.PathColor", N.PathColor);
		V("NadePred.BounceColor", N.BounceColor);
		V("NadePred.DetonateColor", N.DetonateColor);
		V("NadePred.StraightThrow", N.StraightThrow);
		V("NadePred.StraightThrowBind", N.StraightThrowBind);
		V("NadePred.OnlyPinPulled", N.OnlyPinPulled);
		V("NadePred.EnemyNades", N.EnemyNades);
		V("NadePred.EnemyColor", N.EnemyColor);
		V("NadePred.AutoRelease.OnlyPinPulled", N.AutoRelease.OnlyPinPulled);
		V("NadePred.AutoRelease.Enabled", N.AutoRelease.Enabled);
		V("NadePred.AutoRelease.Bind", N.AutoRelease.Bind);
		V("NadePred.AutoRelease.Damage", N.AutoRelease.Damage);
		V("NadePred.AutoRelease.MinDamage", N.AutoRelease.MinDamage);
		V("NadePred.AutoRelease.Lethal", N.AutoRelease.Lethal);
		V("NadePred.AutoRelease.Distance", N.AutoRelease.Distance);
		V("NadePred.AutoRelease.MaxDistance", N.AutoRelease.MaxDistance);
		V("NadePred.AutoRelease.Flash", N.AutoRelease.Flash);
		V("NadePred.AutoRelease.MinFlashTime", N.AutoRelease.MinFlashTime);
		V("NadePred.AutoRelease.Extinguish", N.AutoRelease.Extinguish);
	}

	// ---- value <-> text

	std::string ToText(bool Value) { return Value ? "true" : "false"; }
	std::string ToText(int Value) { return std::to_string(Value); }
	const std::string& ToText(const std::string& Value) { return Value; }

	std::string ToText(float Value)
	{
		char Buffer[32];
		std::snprintf(Buffer, sizeof(Buffer), "%g", Value);
		return Buffer;
	}

	std::string ToText(const float (&Value)[4])
	{
		return ToText(Value[0]) + " " + ToText(Value[1]) + " " + ToText(Value[2]) + " " + ToText(Value[3]);
	}

	// stickers: "kit wear scale rotation" for every slot, on one line
	std::string ToText(const StickerSlot (&Value)[MaxStickers])
	{
		std::string Out;
		for (const StickerSlot& S : Value)
		{
			char Buffer[96];
			std::snprintf(Buffer, sizeof(Buffer), "%s%d %g %g %g", Out.empty() ? "" : " ", S.Kit, S.Wear, S.Scale, S.Rotation);
			Out += Buffer;
		}
		return Out;
	}

	void FromText(const std::string& Text, StickerSlot (&Out)[MaxStickers])
	{
		std::istringstream Stream(Text);
		for (StickerSlot& S : Out)
		{
			StickerSlot Read;
			if (!(Stream >> Read.Kit >> Read.Wear >> Read.Scale >> Read.Rotation)) return;
			Read.Kit = (std::max)(Read.Kit, 0);
			Read.Wear = std::clamp(Read.Wear, 0.f, 1.f);
			Read.Scale = std::clamp(Read.Scale, 0.1f, 4.f);
			S = Read;
		}
	}

	// "key mode"
	std::string ToText(const KeyBind& Value)
	{
		return std::to_string(Value.Key) + " " + std::to_string(Value.Mode);
	}

	void FromText(const std::string& Text, KeyBind& Out)
	{
		std::istringstream Stream(Text);
		int Key = 0, Mode = KeyBind::Always;
		if (!(Stream >> Key >> Mode)) return;
		Out.Key = (Key > 0 && Key < 255) ? Key : 0;
		Out.Mode = std::clamp(Mode, 0, 3);
	}

	void FromText(const std::string& Text, bool& Out)
	{
		if (Text == "true" || Text == "1") Out = true;
		else if (Text == "false" || Text == "0") Out = false;
	}

	void FromText(const std::string& Text, int& Out)
	{
		try { Out = std::stoi(Text); } catch (...) {}
	}

	void FromText(const std::string& Text, std::string& Out)
	{
		Out = Text;
	}

	void FromText(const std::string& Text, float& Out)
	{
		try { Out = std::stof(Text); } catch (...) {}
	}

	void FromText(const std::string& Text, float (&Out)[4])
	{
		std::istringstream Stream(Text);
		float Values[4];
		for (float& V : Values)
			if (!(Stream >> V)) return;   // keep the old colour if the line is broken
		std::copy(std::begin(Values), std::end(Values), Out);
	}

	std::string Trim(const std::string& S)
	{
		const auto Begin = S.find_first_not_of(" \t\r\n");
		if (Begin == std::string::npos) return {};
		const auto End = S.find_last_not_of(" \t\r\n");
		return S.substr(Begin, End - Begin + 1);
	}

	fs::path PathFor(const std::string& Name)
	{
		return fs::path(ConfigFile::Folder()) / (Name + ".cfg");
	}
}

std::string ConfigFile::Folder()
{
	fs::path Base;

	PWSTR Documents = nullptr;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &Documents)))
		Base = Documents;
	CoTaskMemFree(Documents);

	if (Base.empty())
		Base = fs::temp_directory_path();

	const fs::path Dir = Base / "CSGO From Scratch" / "Configs";

	std::error_code Error;
	fs::create_directories(Dir, Error);

	return Dir.string();
}

std::vector<std::string> ConfigFile::List()
{
	std::vector<std::string> Names;

	std::error_code Error;
	for (const auto& Entry : fs::directory_iterator(Folder(), Error))
		if (Entry.is_regular_file() && Entry.path().extension() == ".cfg")
			Names.push_back(Entry.path().stem().string());

	std::sort(Names.begin(), Names.end());
	return Names;
}

std::string ConfigFile::CleanName(const std::string& Name)
{
	std::string Out;
	for (char Ch : Name)
		if (std::isalnum(static_cast<unsigned char>(Ch)) || Ch == ' ' || Ch == '-' || Ch == '_')
			Out += Ch;
	return Trim(Out);
}

bool ConfigFile::Save(const std::string& Name)
{
	const std::string Clean = CleanName(Name);
	if (Clean.empty()) return false;

	std::ofstream File(PathFor(Clean), std::ios::trunc);
	if (!File) return false;

	// a bind that is holding a number at its bind value right now: save the real value
	Keybinds::RestoreAll();

	File << "// CSGO From Scratch config\n";
	VisitAll(*GetConfig(), [&](const std::string& Key, const auto& Value)
	{
		File << Key << " = " << ToText(Value) << "\n";
	});
	Keybinds::Save(File);

	return static_cast<bool>(File);
}

bool ConfigFile::Load(const std::string& Name)
{
	const std::string Clean = CleanName(Name);
	if (Clean.empty()) return false;

	std::ifstream File(PathFor(Clean));
	if (!File) return false;

	std::unordered_map<std::string, std::string> Values;
	for (std::string Line; std::getline(File, Line);)
	{
		Line = Trim(Line);
		if (Line.empty() || Line.starts_with("//")) continue;

		const auto Equals = Line.find('=');
		if (Equals == std::string::npos) continue;

		Values[Trim(Line.substr(0, Equals))] = Trim(Line.substr(Equals + 1));
	}

	// Profiles saved before these features use the map's sky and hide dropped gear.
	GetConfig()->World.SkyboxName.clear();
	GetConfig()->World.TintReplacementSkybox = false;
	if (!Values.contains("ESP.DroppedGear.Enabled")) GetConfig()->ESP.DroppedGear = {};
	VisitAll(*GetConfig(), [&](const std::string& Key, auto& Value)
	{
		if (auto It = Values.find(Key); It != Values.end())
		{
			FromText(It->second, Value);
			return;
		}

		// configs from before key binds had "<feature>.Key = <vk>" (0 = always on)
		if constexpr (std::is_same_v<std::remove_cvref_t<decltype(Value)>, KeyBind>)
		{
			if (Key.size() > 5 && Key.ends_with(".Bind"))
				if (auto Old = Values.find(Key.substr(0, Key.size() - 5) + ".Key"); Old != Values.end())
				{
					int OldKey = 0;
					FromText(Old->second, OldKey);
					Value.Key = (OldKey > 0 && OldKey < 255) ? OldKey : 0;
					if (!Value.Key) Value.Mode = KeyBind::Always;
					else if (Value.Mode == KeyBind::Always) Value.Mode = KeyBind::Hold;
				}
		}
	});
	if (Values.contains("AntiAim.JitterRange") && !Values.contains("AntiAim.JitterPattern")
		&& !Values.contains("AntiAim.JitterInterval"))
	{
		// Older configs alternated between the two extremes every command.
		GetConfig()->AntiAim.JitterPattern = 0;
		GetConfig()->AntiAim.JitterInterval = 1;
	}
	// Older configs saved the individual sound toggles without a master switch.
	const bool HasHitSound = Values.contains("Misc.HitSound");
	const bool HasKillSound = Values.contains("Misc.KillSound");
	if (!Values.contains("Misc.Sounds") && (HasHitSound || HasKillSound))
	{
		auto& Settings = GetConfig()->Misc;
		Settings.HitSound = HasHitSound && Settings.HitSound;
		Settings.KillSound = HasKillSound && Settings.KillSound;
		Settings.Sounds = Settings.HitSound || Settings.KillSound;
	}
	Keybinds::Load(Values);

	return true;
}

bool ConfigFile::Remove(const std::string& Name)
{
	const std::string Clean = CleanName(Name);
	if (Clean.empty()) return false;

	std::error_code Error;
	return fs::remove(PathFor(Clean), Error);
}

void ConfigFile::ResetToDefaults()
{
	Keybinds::Clear();
	*GetConfig() = Config{};
}

void ConfigFile::ForEachSetting(const std::function<void(const std::string& Name, void* Address, SettingType Type)>& Fn)
{
	VisitAll(*GetConfig(), [&](const std::string& Key, auto& Value)
	{
		using T = std::remove_cvref_t<decltype(Value)>;
		if constexpr (std::is_same_v<T, bool>) Fn(Key, &Value, SettingType::Bool);
		else if constexpr (std::is_same_v<T, int>) Fn(Key, &Value, SettingType::Int);
		else if constexpr (std::is_same_v<T, float>) Fn(Key, &Value, SettingType::Float);
		else if constexpr (std::is_same_v<T, KeyBind>) Fn(Key, &Value, SettingType::KeyBind);
	});
}
