#pragma once

#include <ostream>
#include <string>
#include <unordered_map>

#include "Config.h"

// Key binds for any menu option. Right-click a toggle, combo or slider in the menu to bind it.
//
// A bind is stored by the option's config name ("Aim.Rage.Enabled"), so it is saved in config files
// with everything else. Only options that ConfigFile knows about (bools, ints, floats) can be bound.
//
//   on / off options:  Toggle (press flips it), Hold (on while held), Hold off (off while held)
//   numbers / lists:   Toggle (press switches to the bind's value and back), Hold (the bind's
//                      value while held), Cycle (lists only: press picks the next entry)
//
// Separately, every feature has a KeyBind (Config.h) that decides when it runs: always on, hold,
// toggle or hold off. Those are edited with BindEditor and checked with IsActive / IsOn.
namespace Keybinds
{
	// is this feature's key bind letting it run right now? (no key = always)
	bool IsActive(const KeyBind& Bind);

	// S.Enabled && IsActive(S.Bind), for the config sections that have both
	template <class T>
	bool IsOn(const T& S) { return S.Enabled && IsActive(S.Bind); }
	inline bool IsOn(bool Enabled, const KeyBind& Bind) { return Enabled && IsActive(Bind); }

	// one row: [mode] [key]. Returns true when something changed.
	bool BindEditor(const char* Id, KeyBind* Bind);

	// Menu: call right after a feature's switch. Right-clicking the switch opens a popup with the
	// feature's key and mode; a bound key is shown after the switch.
	void AttachFeature(KeyBind* Bind, const char* Name);

	enum Mode : int { Toggle = 0, Hold = 1, HoldOff = 2, Cycle = 3 };

	struct Bind
	{
		int Key = 0;            // virtual-key code, 0 = not bound
		int Mode = Toggle;
		float Value = 0.f;      // numbers / lists: what the option is set to while the bind is on
		int Count = 0;          // lists: number of entries (for Cycle)

		// runtime only
		bool WasDown = false;
		bool Active = false;    // numbers: Value is applied right now
		float Saved = 0.f;      // numbers: what to go back to
	};

	// Every frame (from Present): runs the option binds and keeps every KeyBind's Held / Toggled current.
	// Keys don't count while the menu is open or the game is not in front.
	void Update(bool MenuOpen);

	// Menu: call right after the widget that edits Address (a field of GetConfig()).
	// Right-clicking that widget opens the bind popup; a bound key is shown after the widget.
	// Items / ItemCount: the entries of a combo. Min / Max: the range of a slider.
	void Attach(void* Address, const char* const* Items = nullptr, int ItemCount = 0, float Min = 0.f, float Max = 0.f);

	// A button that shows Key's name; click it and press any key (mouse buttons too) to change it.
	// Escape sets it to 0, which shows NoneText. Returns true when the key changed.
	bool KeyButton(const char* Id, int* Key, const char* NoneText = "None", float Width = 150.f);

	std::string KeyName(int Key);

	// GetAsyncKeyState, but only while the game window is in front
	bool IsKeyDown(int Key);

	// puts numbers back that a bind changed, so saving doesn't store the bind's value
	void RestoreAll();
	void Clear();

	// config files: "Bind.<option> = key mode value count"
	void Save(std::ostream& Out);
	void Load(const std::unordered_map<std::string, std::string>& Values);
}
