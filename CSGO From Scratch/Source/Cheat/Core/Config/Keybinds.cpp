#include "Keybinds.h"
#include "ConfigFile.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <ImGui/imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace
{
	struct Setting
	{
		std::string Name;
		void* Address;
		ConfigFile::SettingType Type;
	};

	std::unordered_map<std::string, Setting>& ByName()
	{
		static std::unordered_map<std::string, Setting> Map;
		return Map;
	}

	std::unordered_map<const void*, const Setting*>& ByAddress()
	{
		static std::unordered_map<const void*, const Setting*> Map;
		return Map;
	}

	// GetConfig() is one static object, so the addresses never change
	void BuildRegistry()
	{
		static bool Built = false;
		if (Built) return;
		Built = true;

		ConfigFile::ForEachSetting([](const std::string& Name, void* Address, ConfigFile::SettingType Type)
		{
			auto [It, Inserted] = ByName().emplace(Name, Setting{ Name, Address, Type });
			if (Inserted) ByAddress()[Address] = &It->second;
		});
	}

	const Setting* FindByAddress(const void* Address)
	{
		BuildRegistry();
		auto It = ByAddress().find(Address);
		return It != ByAddress().end() ? It->second : nullptr;
	}

	const Setting* FindByName(const std::string& Name)
	{
		BuildRegistry();
		auto It = ByName().find(Name);
		return It != ByName().end() ? &It->second : nullptr;
	}

	std::unordered_map<std::string, Keybinds::Bind>& Binds()
	{
		static std::unordered_map<std::string, Keybinds::Bind> Map;
		return Map;
	}

	float GetNumber(const Setting& S)
	{
		if (S.Type == ConfigFile::SettingType::Int) return static_cast<float>(*static_cast<int*>(S.Address));
		if (S.Type == ConfigFile::SettingType::Float) return *static_cast<float*>(S.Address);
		return *static_cast<bool*>(S.Address) ? 1.f : 0.f;
	}

	void SetNumber(const Setting& S, float Value)
	{
		if (S.Type == ConfigFile::SettingType::Int) *static_cast<int*>(S.Address) = static_cast<int>(std::lround(Value));
		else if (S.Type == ConfigFile::SettingType::Float) *static_cast<float*>(S.Address) = Value;
		else *static_cast<bool*>(S.Address) = Value != 0.f;
	}

	// a number bind that is on goes back to the value from before
	void Deactivate(const Setting& S, Keybinds::Bind& B)
	{
		if (B.Active) SetNumber(S, B.Saved);
		B.Active = false;
	}

	void Activate(const Setting& S, Keybinds::Bind& B)
	{
		if (B.Active) return;
		B.Saved = GetNumber(S);
		SetNumber(S, B.Value);
		B.Active = true;
	}

	HWND GameWindow()
	{
		static HWND Window = nullptr;
		if (!Window) Window = FindWindowA("Valve001", nullptr);
		return Window;
	}

	// key capture for KeyButton
	ImGuiID CapturingId = 0;
	bool CaptureSnapshot[256] = {};

	bool RawDown(int Key)
	{
		return (GetAsyncKeyState(Key) & 0x8000) != 0;
	}

	const char* ModeName(int Mode)
	{
		switch (Mode)
		{
		case Keybinds::Hold: return "Hold";
		case Keybinds::HoldOff: return "Hold off";
		case Keybinds::Cycle: return "Cycle";
		default: return "Toggle";
		}
	}
}

namespace Keybinds
{
	bool IsActive(const KeyBind& B)
	{
		if (B.Key <= 0 || B.Mode == KeyBind::Always) return true;
		switch (B.Mode)
		{
		case KeyBind::Hold: return B.Held;
		case KeyBind::Toggle: return B.Toggled;
		case KeyBind::HoldOff: return !B.Held;
		default: return true;
		}
	}

	bool BindEditor(const char* Id, KeyBind* B)
	{
		static const char* Modes[] = { "Always on", "Hold", "Toggle", "Hold off" };

		ImGui::PushID(Id);
		bool Changed = false;

		ImGui::SetNextItemWidth(110.f);
		const int OldMode = B->Mode;
		if (ImGui::Combo("##Mode", &B->Mode, Modes, IM_ARRAYSIZE(Modes)))
		{
			Changed = true;
			if (B->Mode != OldMode) B->Toggled = false;   // a new toggle starts off
		}
		ImGui::SetItemTooltip("Always on: runs whenever it is enabled.\nHold: only while the key is held.\nToggle: the key turns it on / off.\nHold off: runs except while the key is held.");

		ImGui::SameLine();
		ImGui::BeginDisabled(B->Mode == KeyBind::Always);
		Changed |= KeyButton("##Key", &B->Key, "No key", 130.f);
		ImGui::EndDisabled();

		// show whether it is live right now
		if (B->Mode != KeyBind::Always && B->Key)
		{
			ImGui::SameLine();
			ImGui::AlignTextToFramePadding();
			if (IsActive(*B)) ImGui::TextColored(ImVec4(0.45f, 0.72f, 1.f, 1.f), "active");
			else ImGui::TextDisabled("inactive");
		}

		ImGui::PopID();
		return Changed;
	}

	bool IsKeyDown(int Key)
	{
		if (Key <= 0 || Key > 254) return false;
		if (GetForegroundWindow() != GameWindow()) return false;
		return RawDown(Key);
	}

	std::string KeyName(int Key)
	{
		switch (Key)
		{
		case 0: return "None";
		case VK_LBUTTON: return "Mouse 1";
		case VK_RBUTTON: return "Mouse 2";
		case VK_MBUTTON: return "Mouse 3";
		case VK_XBUTTON1: return "Mouse 4";
		case VK_XBUTTON2: return "Mouse 5";
		case VK_CANCEL: return "Break";
		default: break;
		}

		UINT Scan = MapVirtualKeyA(static_cast<UINT>(Key), MAPVK_VK_TO_VSC);

		// keys from the grey block need the extended bit, or GetKeyNameText names the numpad key
		switch (Key)
		{
		case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
		case VK_PRIOR: case VK_NEXT: case VK_HOME: case VK_END:
		case VK_INSERT: case VK_DELETE: case VK_DIVIDE: case VK_NUMLOCK:
		case VK_RCONTROL: case VK_RMENU: case VK_LWIN: case VK_RWIN: case VK_APPS:
			Scan |= 0x100;
			break;
		default:
			break;
		}

		char Buffer[64] = {};
		if (Scan && GetKeyNameTextA(static_cast<LONG>(Scan << 16), Buffer, sizeof(Buffer)) > 0)
			return Buffer;

		std::snprintf(Buffer, sizeof(Buffer), "Key 0x%02X", Key);
		return Buffer;
	}

	bool KeyButton(const char* Id, int* Key, const char* NoneText, float Width)
	{
		const ImGuiID MyId = ImGui::GetID(Id);
		const bool Capturing = CapturingId == MyId;

		const std::string Text = Capturing ? std::string("press a key...") : (*Key ? KeyName(*Key) : std::string(NoneText));
		const std::string Label = Text + "###" + Id;

		if (ImGui::Button(Label.c_str(), ImVec2(Width, 0.f)) && !Capturing)
		{
			CapturingId = MyId;
			for (int K = 1; K < 256; ++K) CaptureSnapshot[K] = RawDown(K);   // keys already down don't count
			return false;
		}
		if (Capturing) ImGui::SetItemTooltip("Press any key or mouse button. Escape clears it.");

		if (!Capturing) return false;

		for (int K = 1; K < 255; ++K)
		{
			const bool Down = RawDown(K);
			if (Down && !CaptureSnapshot[K])
			{
				*Key = K == VK_ESCAPE ? 0 : K;
				CapturingId = 0;
				return true;
			}
			CaptureSnapshot[K] = Down;   // let go: pressing it again counts
		}
		return false;
	}

	void Update(bool MenuOpen)
	{
		const bool Allowed = !MenuOpen && CapturingId == 0 && GetForegroundWindow() == GameWindow();

		// feature key binds
		BuildRegistry();
		for (auto& [Name, S] : ByName())
		{
			if (S.Type != ConfigFile::SettingType::KeyBind) continue;
			KeyBind& B = *static_cast<KeyBind*>(S.Address);

			const bool Down = Allowed && B.Key > 0 && B.Key < 255 && RawDown(B.Key);
			if (Down && !B.WasDown) B.Toggled = !B.Toggled;
			B.WasDown = Down;
			B.Held = Down;
		}

		// option binds
		for (auto& [Name, B] : Binds())
		{
			const Setting* S = FindByName(Name);
			if (!S || S->Type == ConfigFile::SettingType::KeyBind) continue;

			const bool Down = Allowed && B.Key > 0 && B.Key < 255 && RawDown(B.Key);
			const bool Pressed = Down && !B.WasDown;
			const bool Released = !Down && B.WasDown;
			B.WasDown = Down;
			if (!Pressed && !Released) continue;

			if (S->Type == ConfigFile::SettingType::Bool)
			{
				bool& Value = *static_cast<bool*>(S->Address);
				switch (B.Mode)
				{
				case Hold:    if (Pressed) Value = true;  else Value = false; break;
				case HoldOff: if (Pressed) Value = false; else Value = true;  break;
				default:      if (Pressed) Value = !Value; break;
				}
				continue;
			}

			switch (B.Mode)
			{
			case Hold:
				if (Pressed) Activate(*S, B);
				else Deactivate(*S, B);
				break;
			case Cycle:
				if (Pressed && S->Type == ConfigFile::SettingType::Int && B.Count > 0)
				{
					int& Value = *static_cast<int*>(S->Address);
					Value = (std::clamp(Value, 0, B.Count - 1) + 1) % B.Count;
				}
				break;
			default:
				if (Pressed)
				{
					if (B.Active) Deactivate(*S, B);
					else Activate(*S, B);
				}
				break;
			}
		}
	}

	void Attach(void* Address, const char* const* Items, int ItemCount, float Min, float Max)
	{
		const Setting* S = FindByAddress(Address);
		if (!S || S->Type == ConfigFile::SettingType::KeyBind) return;

		const bool IsBool = S->Type == ConfigFile::SettingType::Bool;
		const bool IsList = Items && ItemCount > 0 && S->Type == ConfigFile::SettingType::Int;

		// the bound key, after the widget
		if (auto It = Binds().find(S->Name); It != Binds().end())
		{
			if (IsList) It->second.Count = ItemCount;
			if (It->second.Key)
			{
				const std::string Tag = "[" + KeyName(It->second.Key) + "]";
				const ImVec2 RectMin = ImGui::GetItemRectMin(), RectMax = ImGui::GetItemRectMax();
				const float Height = ImGui::GetTextLineHeight();
				ImGui::GetWindowDrawList()->AddText(ImVec2(RectMax.x + 6.f, (RectMin.y + RectMax.y - Height) * 0.5f),
					ImGui::GetColorU32(ImVec4(0.45f, 0.72f, 1.f, It->second.Active ? 1.f : 0.75f)), Tag.c_str());
			}
		}

		ImGui::PushID(Address);

		if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
			ImGui::OpenPopup("##KeyBind");

		if (ImGui::BeginPopup("##KeyBind"))
		{
			auto [It, Created] = Binds().try_emplace(S->Name);
			Bind& B = It->second;
			if (Created)
			{
				B.Mode = IsBool ? Toggle : Hold;
				B.Value = GetNumber(*S);
			}
			if (IsList) B.Count = ItemCount;

			ImGui::TextDisabled("Key bind: %s", S->Name.c_str());

			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted("Key ");
			ImGui::SameLine(70.f);
			KeyButton("##BindKey", &B.Key, "None", 170.f);

			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted("Mode");
			ImGui::SameLine(70.f);
			ImGui::SetNextItemWidth(170.f);
			if (ImGui::BeginCombo("##BindMode", ModeName(B.Mode)))
			{
				const int Modes[] = { Toggle, Hold, HoldOff, Cycle };
				for (int M : Modes)
				{
					if (M == HoldOff && !IsBool) continue;
					if (M == Cycle && !IsList) continue;
					if (ImGui::Selectable(ModeName(M), B.Mode == M) && B.Mode != M)
					{
						Deactivate(*S, B);
						B.Mode = M;
					}
				}
				ImGui::EndCombo();
			}

			if (!IsBool && B.Mode != Cycle)
			{
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("Value");
				ImGui::SameLine(70.f);
				ImGui::SetNextItemWidth(170.f);

				bool Changed = false;
				if (IsList)
				{
					int Value = std::clamp(static_cast<int>(std::lround(B.Value)), 0, ItemCount - 1);
					if ((Changed = ImGui::Combo("##BindValue", &Value, Items, ItemCount))) B.Value = static_cast<float>(Value);
				}
				else if (S->Type == ConfigFile::SettingType::Int)
				{
					int Value = static_cast<int>(std::lround(B.Value));
					Changed = Max > Min ? ImGui::SliderInt("##BindValue", &Value, static_cast<int>(Min), static_cast<int>(Max))
						: ImGui::InputInt("##BindValue", &Value);
					if (Changed) B.Value = static_cast<float>(Value);
				}
				else
				{
					Changed = Max > Min ? ImGui::SliderFloat("##BindValue", &B.Value, Min, Max, "%.2f")
						: ImGui::InputFloat("##BindValue", &B.Value);
				}

				// a change while the bind is on shows up straight away
				if (Changed && B.Active) SetNumber(*S, B.Value);
				ImGui::TextDisabled(B.Mode == Hold ? "While the key is held the option uses this value." :
					"The key switches the option between this value and its own.");
			}
			else if (IsBool)
			{
				ImGui::TextDisabled(B.Mode == Hold ? "On while the key is held." : B.Mode == HoldOff ? "Off while the key is held." :
					"The key turns it on / off.");
			}
			else
			{
				ImGui::TextDisabled("The key picks the next entry.");
			}

			if (ImGui::Button("Remove bind"))
			{
				Deactivate(*S, B);
				Binds().erase(It);
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button("Close"))
				ImGui::CloseCurrentPopup();

			ImGui::EndPopup();
		}

		ImGui::PopID();
	}

	void AttachFeature(KeyBind* B, const char* Name)
	{
		static const char* Modes[] = { "Always on", "Hold", "Toggle", "Hold off" };

		const bool Bound = B->Key && B->Mode != KeyBind::Always;
		if (Bound)
		{
			const std::string Tag = "[" + KeyName(B->Key) + "]";
			const ImVec2 RectMin = ImGui::GetItemRectMin(), RectMax = ImGui::GetItemRectMax();
			const float Height = ImGui::GetTextLineHeight();
			ImGui::GetWindowDrawList()->AddText(ImVec2(RectMax.x + 6.f, (RectMin.y + RectMax.y - Height) * 0.5f),
				ImGui::GetColorU32(IsActive(*B) ? ImVec4(0.45f, 0.72f, 1.f, 1.f) : ImVec4(1.f, 1.f, 1.f, 0.4f)), Tag.c_str());
		}

		ImGui::PushID(B);

		if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
			ImGui::OpenPopup("##FeatureBind");

		if (ImGui::BeginPopup("##FeatureBind"))
		{
			ImGui::TextDisabled("Key bind: %s", Name);

			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted("Key ");
			ImGui::SameLine(70.f);
			if (KeyButton("##BindKey", &B->Key, "None", 170.f) && B->Key && B->Mode == KeyBind::Always)
			{
				B->Mode = KeyBind::Hold;   // a key with "always on" would do nothing
				B->Toggled = false;
			}

			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted("Mode");
			ImGui::SameLine(70.f);
			ImGui::SetNextItemWidth(170.f);
			const int OldMode = B->Mode;
			if (ImGui::Combo("##BindMode", &B->Mode, Modes, IM_ARRAYSIZE(Modes)) && B->Mode != OldMode)
				B->Toggled = false;   // a new toggle starts off

			ImGui::TextDisabled(B->Mode == KeyBind::Hold ? "Runs while the key is held." :
				B->Mode == KeyBind::Toggle ? "The key turns it on / off." :
				B->Mode == KeyBind::HoldOff ? "Runs except while the key is held." : "Runs whenever the switch is on.");

			if (B->Key && B->Mode != KeyBind::Always)
				ImGui::TextColored(IsActive(*B) ? ImVec4(0.45f, 0.72f, 1.f, 1.f) : ImVec4(1.f, 1.f, 1.f, 0.4f),
					IsActive(*B) ? "Active now" : "Inactive now");

			if (ImGui::Button("Remove bind"))
			{
				B->Key = 0;
				B->Mode = KeyBind::Always;
				B->Toggled = false;
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button("Close"))
				ImGui::CloseCurrentPopup();

			ImGui::EndPopup();
		}

		ImGui::PopID();
	}

	void RestoreAll()
	{
		for (auto& [Name, B] : Binds())
			if (const Setting* S = FindByName(Name))
				Deactivate(*S, B);
	}

	void Clear()
	{
		Binds().clear();
		CapturingId = 0;
	}

	void Save(std::ostream& Out)
	{
		for (const auto& [Name, B] : Binds())
		{
			if (!B.Key) continue;
			char Value[32];
			std::snprintf(Value, sizeof(Value), "%g", B.Value);
			Out << "Bind." << Name << " = " << B.Key << " " << B.Mode << " " << Value << " " << B.Count << "\n";
		}
	}

	void Load(const std::unordered_map<std::string, std::string>& Values)
	{
		// the numbers a bind had changed belong to the old config: drop them, don't put them back
		Clear();

		for (const auto& [Key, Text] : Values)
		{
			if (Key.rfind("Bind.", 0) != 0) continue;

			const std::string Name = Key.substr(5);
			const Setting* S = FindByName(Name);
			if (!S || S->Type == ConfigFile::SettingType::KeyBind) continue;

			Bind B;
			std::istringstream Stream(Text);
			if (!(Stream >> B.Key >> B.Mode)) continue;
			Stream >> B.Value >> B.Count;
			if (B.Key <= 0 || B.Key > 254) continue;
			B.Mode = std::clamp(B.Mode, 0, 3);

			Binds()[Name] = B;
		}
	}
}
