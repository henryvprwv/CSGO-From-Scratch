#include "Menu.h"

#include <d3d9.h>

#include <ImGui/imgui.h>
#include <ImGui/imgui_impl_dx9.h>
#include <ImGui/imgui_impl_win32.h>

#include <Core/Config/Config.h>
#include <Core/Config/ConfigFile.h>
#include <Features/Aim/ShotLog.h>
#include <Features/Visuals/Visuals.h>
#include <Core/Config/Keybinds.h>
#include <Features/Visuals/Chams.h>
#include <Features/AntiAim/AntiAim.h>
#include <Features/Skins/SkinChanger.h>
#include "Widgets.h"
#include <Core/Assets/GameAssets.h>

#include <string>
#include <vector>

namespace
{
	// "Key  [button]" on one row: click the button, then press any key or mouse button
	void KeyRow(const char* Label, const char* Id, int* Key, const char* NoneText = "Always on")
	{
		Keybinds::KeyButton(Id, Key, NoneText);
		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Label);
	}

	void DrawConfigTab()
	{
		static std::vector<std::string> Configs = ConfigFile::List();
		static int Selected = -1;
		static char NameBuffer[64] = {};
		static std::string Status;
		static bool ConfirmDelete = false;

		auto Refresh = [&]
		{
			Configs = ConfigFile::List();
			if (Selected >= static_cast<int>(Configs.size())) Selected = -1;
		};

		auto SelectByName = [&](const std::string& Name)
		{
			Selected = -1;
			for (int I = 0; I < static_cast<int>(Configs.size()); ++I)
				if (Configs[I] == Name) Selected = I;
		};

		// ---- list
		if (ImGui::BeginListBox("##Configs", ImVec2(-FLT_MIN, 8.f * ImGui::GetTextLineHeightWithSpacing())))
		{
			for (int I = 0; I < static_cast<int>(Configs.size()); ++I)
			{
				if (ImGui::Selectable(Configs[I].c_str(), I == Selected))
				{
					Selected = I;
					ConfirmDelete = false;
					strncpy_s(NameBuffer, Configs[I].c_str(), _TRUNCATE);
				}

				// double-click loads
				if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
					Status = ConfigFile::Load(Configs[I]) ? "Loaded " + Configs[I] : "Could not load " + Configs[I];
			}
			ImGui::EndListBox();
		}

		ImGui::InputTextWithHint("##Name", "config name", NameBuffer, sizeof(NameBuffer));

		const std::string Name = ConfigFile::CleanName(NameBuffer);
		const bool HasName = !Name.empty();

		// ---- buttons
		ImGui::BeginDisabled(!HasName);
		if (ImGui::Button("Save"))
		{
			if (ConfigFile::Save(Name))
			{
				Status = "Saved " + Name;
				Refresh();
				SelectByName(Name);
			}
			else Status = "Could not save " + Name;
			ConfirmDelete = false;
		}

		ImGui::SameLine();
		if (ImGui::Button("Load"))
		{
			Status = ConfigFile::Load(Name) ? "Loaded " + Name : "Could not load " + Name;
			ConfirmDelete = false;
		}

		ImGui::SameLine();
		if (!ConfirmDelete)
		{
			if (ImGui::Button("Delete"))
				ConfirmDelete = true;
		}
		else
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.15f, 0.15f, 1.f));
			if (ImGui::Button("Really delete?"))
			{
				Status = ConfigFile::Remove(Name) ? "Deleted " + Name : "Could not delete " + Name;
				ConfirmDelete = false;
				Refresh();
				Selected = -1;
			}
			ImGui::PopStyleColor();
		}
		ImGui::EndDisabled();

		ImGui::SameLine();
		if (ImGui::Button("Refresh"))
		{
			Refresh();
			ConfirmDelete = false;
		}

		ImGui::Separator();

		if (ImGui::Button("Reset all settings"))
		{
			ConfigFile::ResetToDefaults();
			Status = "Settings reset to defaults";
		}

		ImGui::SameLine();
		if (ImGui::Button("Open folder"))
			ShellExecuteA(nullptr, "open", ConfigFile::Folder().c_str(), nullptr, nullptr, SW_SHOWNORMAL);

		if (!Status.empty())
			ImGui::TextDisabled("%s", Status.c_str());
	}
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

Menu* GetMenu()
{
	static Menu GMenu{};
	return &GMenu;
}

void Menu::Render(IDirect3DDevice9* Device)
{
	if (!Initialized)
	{
		Window = FindWindowA("Valve001", nullptr);
		if (!Window) return;

		ImGui::CreateContext();
		ImGui::GetIO().IniFilename = nullptr; // don't write imgui.ini into the game folder
		ImGui::StyleColorsDark();
		UI::Setup();

		ImGui_ImplWin32_Init(Window);
		ImGui_ImplDX9_Init(Device);

		OriginalWndProc = reinterpret_cast<WNDPROC>(
			SetWindowLongPtrW(Window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&Menu::WndProc)));

		Initialized = true;
	}

	// the game renders with sRGB writes on and some channels masked; ImGui expects neither
	DWORD OldColorWrite = 0, OldSRGBWrite = 0;
	Device->GetRenderState(D3DRS_COLORWRITEENABLE, &OldColorWrite);
	Device->GetRenderState(D3DRS_SRGBWRITEENABLE, &OldSRGBWrite);
	Device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xFFFFFFFF);
	Device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);

	ImGui_ImplDX9_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	// the game hides the OS cursor, so let ImGui draw one while the menu is open
	ImGui::GetIO().MouseDrawCursor = Open;

	GameAssets::Pump(Device);

	Keybinds::Update(Open);

	GetVisuals()->Draw();
	GetShotLog()->Draw();

	if (Open)
		Draw();

	ImGui::EndFrame();
	ImGui::Render();
	ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());

	Device->SetRenderState(D3DRS_COLORWRITEENABLE, OldColorWrite);
	Device->SetRenderState(D3DRS_SRGBWRITEENABLE, OldSRGBWrite);
}

void Menu::OnResetBefore()
{
	GameAssets::ReleaseTextures();
	if (Initialized) ImGui_ImplDX9_InvalidateDeviceObjects();
}

void Menu::OnResetAfter()
{
	if (Initialized) ImGui_ImplDX9_CreateDeviceObjects();
}

void Menu::Shutdown()
{
	GameAssets::Shutdown();   // stops the loader threads and frees the preview textures

	if (!Initialized) return;
	Initialized = false;
	Open = false;

	SetWindowLongPtrW(Window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(OriginalWndProc));

	ImGui_ImplDX9_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

LRESULT CALLBACK Menu::WndProc(HWND Window, UINT Msg, WPARAM WParam, LPARAM LParam)
{
	auto Self = GetMenu();

	// bit 30 = key was already down (auto-repeat)
	if (Msg == WM_KEYDOWN && WParam == VK_INSERT && !(LParam & (1 << 30)))
		Self->Open = !Self->Open;

	if (Self->Initialized && Self->Open)
	{
		ImGui_ImplWin32_WndProcHandler(Window, Msg, WParam, LParam);

		// keep mouse/keyboard away from the game while the menu is open.
		// key/button releases still go through so nothing gets stuck down.
		switch (Msg)
		{
		case WM_MOUSEMOVE:
		case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
		case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK:
		case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK:
		case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK:
		case WM_MOUSEWHEEL:  case WM_MOUSEHWHEEL:
		case WM_KEYDOWN:     case WM_SYSKEYDOWN:
		case WM_CHAR:
		case WM_INPUT:       // raw mouse input (m_rawinput 1)
			return 0;
		default:
			break;
		}
	}

	return CallWindowProcW(Self->OriginalWndProc, Window, Msg, WParam, LParam);
}

void Menu::Draw()
{
	ImGui::SetNextWindowSize(ImVec2(800.f, 560.f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(ImVec2(660.f, 420.f), ImVec2(FLT_MAX, FLT_MAX));
	if (!ImGui::Begin("##KingMenu", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
	{
		ImGui::End();
		return;
	}

	UI::WindowBackground();

	static int SelectedTab = 0;
	static const char* TabNames[] = { "Aim", "Anti-aim", "Movement", "Visuals", "Skins", "Misc", "Grenades", "Config", "Info" };

	// left: logo and the list of pages
	ImGui::BeginChild("##Sidebar", ImVec2(170.f, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
	{
		UI::Logo("K", "KING", "CS:GO");
		ImGui::Dummy(ImVec2(0.f, 4.f));

		auto Tab = [&](int Index)
		{
			if (UI::SidebarTab(TabNames[Index], SelectedTab == Index)) SelectedTab = Index;
		};

		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 3.f));   // tighter list

		UI::SidebarHeading("AIMBOT");
		Tab(0);
		Tab(1);
		UI::SidebarHeading("COMMON");
		Tab(2);
		Tab(3);
		Tab(4);
		Tab(5);
		Tab(6);
		UI::SidebarHeading("SETTINGS");
		Tab(7);
		Tab(8);
		ImGui::PopStyleVar();
	}
	ImGui::EndChild();

	ImGui::SameLine();

	// right: the selected page on a card
	{
		const ImVec2 Min = ImGui::GetCursorScreenPos();
		const ImVec2 Size = ImGui::GetContentRegionAvail();
		UI::PanelBackground(ImGui::GetWindowDrawList(), Min, ImVec2(Min.x + Size.x, Min.y + Size.y), ImGui::GetStyle().ChildRounding);
	}
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.f, 14.f));
	ImGui::BeginChild("##Content", ImVec2(0.f, 0.f), ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PopStyleVar();

	ImGui::PushStyleColor(ImGuiCol_Text, UI::Muted);
	ImGui::TextUnformatted(TabNames[SelectedTab]);
	ImGui::PopStyleColor();
	ImGui::Spacing();

	constexpr ImGuiColorEditFlags ColorFlags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar;

	{
		if (SelectedTab == 0)
		{
			auto& S = GetConfig()->Aim;

			UI::Section("Trigger bot");
			UI::Toggle("Enabled##Trigger", &S.TriggerBot.Enabled, &S.TriggerBot.Bind);

			ImGui::BeginDisabled(!S.TriggerBot.Enabled);
			{

				UI::Toggle("Auto stop", &S.TriggerBot.AutoStop);
				UI::Toggle("Auto scope", &S.TriggerBot.AutoScope);
			}
			ImGui::EndDisabled();

			UI::Section("Recoil");
			UI::Toggle("Recoil control", &S.RecoilControl);

			UI::Section("Backtrack");
			UI::Toggle("Enabled##Backtrack", &S.Backtrack.Enabled, &S.Backtrack.Bind);
			ImGui::SetItemTooltip("When you shoot, hits the enemy where they were a few ticks ago if that is closer to your crosshair. The trigger bot also fires at these old positions.");

			ImGui::BeginDisabled(!S.Backtrack.Enabled);
			{
				UI::SliderFloat("Max time", &S.Backtrack.MaxTime, 0.f, 0.4f, "%.3f s");
				UI::SliderFloat("FOV##Backtrack", &S.Backtrack.Fov, 1.f, 30.f, "%.0f deg");
				UI::Toggle("Draw records", &S.Backtrack.Draw);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##BacktrackColor", S.Backtrack.Color, ColorFlags);
			}
			ImGui::EndDisabled();

			UI::Section("Ragebot");
			UI::Toggle("Enabled##Rage", &S.Rage.Enabled, &S.Rage.Bind);
			ImGui::SetItemTooltip("Finds the best spot on every enemy (through walls too), aims at it and shoots. With backtrack on it also tries the oldest position the server still accepts.");

			ImGui::BeginDisabled(!S.Rage.Enabled);
			{

				UI::Toggle("Silent", &S.Rage.Silent);
				ImGui::SameLine(200.f);
				UI::Toggle("Auto fire", &S.Rage.AutoFire);
				UI::SliderFloat("FOV##Rage", &S.Rage.Fov, 1.f, 180.f, "%.0f deg");

				static const char* TargetModes[] = { "Closest to crosshair", "Most damage", "Lowest health" };
				UI::Combo("Target", &S.Rage.Target, TargetModes, IM_ARRAYSIZE(TargetModes));

				ImGui::TextUnformatted("Hitboxes");
				UI::Toggle("Head", &S.Rage.Head);       ImGui::SameLine(140.f);
				UI::Toggle("Chest", &S.Rage.Chest);     ImGui::SameLine(280.f);
				UI::Toggle("Stomach", &S.Rage.Stomach);
				UI::Toggle("Arms", &S.Rage.Arms);       ImGui::SameLine(140.f);
				UI::Toggle("Legs", &S.Rage.Legs);       ImGui::SameLine(280.f);
				UI::Toggle("Feet", &S.Rage.Feet);

				UI::SliderFloat("Head scale", &S.Rage.HeadScale, 0.f, 0.95f, "%.2f");
				ImGui::SetItemTooltip("Multipoint: how far towards the edge of the hitbox extra points go. 0 = centre only.");
				UI::SliderFloat("Body scale", &S.Rage.BodyScale, 0.f, 0.95f, "%.2f");
				UI::Toggle("Show aim point", &S.Rage.ShowAim);
				ImGui::SetItemTooltip("Red marker (and a line from your crosshair) on the point the ragebot aims at.\nOrange: a target it is scoping for from where you will be (scope ahead).");
				UI::Toggle("Show multipoints", &S.Rage.ShowPoints);
				ImGui::SetItemTooltip("Draws the points the ragebot scans on the enemies: hitbox centres bright, multipoints dimmer,\nthe point it aims at in red. Only while the ragebot is scanning (gun out, enemy in its FOV).");
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##PointColor", S.Rage.PointColor, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);

				UI::Toggle("Auto wall", &S.Rage.AutoWall);
				UI::SliderInt("Min damage", &S.Rage.MinDamage, 1, 120);
				ImGui::BeginDisabled(!S.Rage.AutoWall);
				UI::SliderInt("Min damage (wall)", &S.Rage.MinDamageWall, 1, 120);
				ImGui::EndDisabled();
				UI::Toggle("Lethal override", &S.Rage.LethalOverride);
				ImGui::SetItemTooltip("Shoot whenever the damage kills, even below min damage.");
				ImGui::SameLine(200.f);
				UI::Toggle("Prefer body", &S.Rage.PreferBody);
				ImGui::SetItemTooltip("If a body shot kills, take it over a head shot.");

				UI::SliderInt("Hit chance", &S.Rage.HitChance, 0, 100, "%d%%");
				UI::SliderInt("Samples", &S.Rage.HitChanceSamples, 16, 256);
				UI::Toggle("Hit chance needs damage", &S.Rage.HitChanceDamage);
				ImGui::SetItemTooltip("A spread ray only counts as a hit if the bullet gets through the walls on its way and still does your min damage.\nOff: any ray that touches the target's hitboxes counts (faster, but walls and arm / leg grazes count as hits).");
				UI::Toggle("Shot log", &S.Rage.ShotLog);
				ImGui::SetItemTooltip("Top left of the screen (and the console): every ragebot shot, hit or missed, and why.\nresolver: the bullet went through where the hitboxes were and did nothing (desync / fake angles).\nspread: inaccuracy threw it off.  wall: it stopped in a wall the autowall thought it would get through.");
				ImGui::SameLine(200.f);
				UI::Toggle("Console: only KING", &S.Rage.ConsoleOnlyLogs);
				ImGui::SetItemTooltip("The game console (~) only shows lines with [KING] in them; everything the game prints is hidden.\nUses con_filter_enable / con_filter_text; your own values come back when this is turned off or the cheat unloads.");
				UI::Toggle("Auto stop", &S.Rage.AutoStop);
				ImGui::SameLine(200.f);
				UI::Toggle("Auto scope", &S.Rage.AutoScope);
				ImGui::BeginDisabled(!S.Rage.AutoScope);
				UI::SliderFloat("Scope ahead", &S.Rage.ScopeAhead, 0.f, 0.5f, "%.2f s");
				ImGui::SetItemTooltip("Quick scope: also checks from where your eye will be this far ahead (your current speed),\nso it scopes while you are still peeking and the shot is ready when you get there. 0 = only from where you are.");
				ImGui::EndDisabled();
				ImGui::BeginDisabled(!S.Rage.AutoStop);
				static const char* StopModes[] = { "Full stop", "Slow walk" };
				UI::Combo("Auto stop mode", &S.Rage.AutoStopMode, StopModes, IM_ARRAYSIZE(StopModes));
				ImGui::SetItemTooltip("Full stop: brakes to a standstill before the shot.\nSlow walk: keeps you moving the way you are going, just under the speed where the gun starts losing accuracy (34%% of the weapon's speed).");
				ImGui::EndDisabled();
			}
			ImGui::EndDisabled();

		}

		if (SelectedTab == 1)
		{
			auto& S = GetConfig()->AntiAim;

			UI::Toggle("Enabled##AntiAim", &S.Enabled, &S.Bind);
			ImGui::SetItemTooltip("Turns the angles the server gets away from where you look. Your screen doesn't move. Off while shooting, knifing, using, throwing and on ladders.");

			ImGui::BeginDisabled(!S.Enabled);
			{
				static const char* Pitches[] = { "Off", "Down", "Up", "Zero", "Jitter" };
				UI::Combo("Pitch", &S.Pitch, Pitches, IM_ARRAYSIZE(Pitches));

				static const char* Bases[] = { "View angles", "At targets" };
				UI::Combo("Yaw base", &S.YawBase, Bases, IM_ARRAYSIZE(Bases));
				ImGui::SetItemTooltip("At targets: the yaw is relative to the enemy closest to your crosshair.");

				static const char* Yaws[] = { "Off", "Backward", "Spin", "Jitter", "Sideways" };
				UI::Combo("Yaw", &S.Yaw, Yaws, IM_ARRAYSIZE(Yaws));

				UI::SliderFloat("Yaw offset", &S.YawOffset, -180.f, 180.f, "%.0f deg");

				ImGui::BeginDisabled(S.Yaw != 3);
				UI::SliderFloat("Jitter range", &S.JitterRange, 0.f, 180.f, "%.0f deg");
				ImGui::EndDisabled();

				ImGui::BeginDisabled(S.Yaw != 2);
				UI::SliderFloat("Spin speed", &S.SpinSpeed, -60.f, 60.f, "%.0f deg/tick");
				ImGui::EndDisabled();

				static const char* Sides[] = { "none", "left", "right", "back" };
				ImGui::Text("Manual side: %s", Sides[GetAntiAim()->GetManualSide()]);
				ImGui::SetItemTooltip("Press a manual key to face that way; press it again to go back to the yaw above.");
				KeyRow("Manual left", "##ManualLeft", &S.ManualLeft, "None");
				KeyRow("Manual right", "##ManualRight", &S.ManualRight, "None");
				KeyRow("Manual back", "##ManualBack", &S.ManualBack, "None");
			}
			ImGui::EndDisabled();

			auto& F = GetConfig()->FakeLag;
			UI::Section("Fake lag");
			UI::Toggle("Fake lag", &F.Enabled, &F.Bind);
			ImGui::SetItemTooltip("Holds your commands back for a few ticks, then sends them together. The server sees you freeze for that time.");

			ImGui::BeginDisabled(!F.Enabled);
			{
				static const char* Modes[] = { "Static", "Adaptive", "Random" };
				UI::Combo("Mode##FakeLag", &F.Mode, Modes, IM_ARRAYSIZE(Modes));
				ImGui::SetItemTooltip("Static: the same delay every cycle.\nAdaptive: more delay the faster you move.\nRandom: a random delay up to the limit each cycle.");

				UI::SliderInt("Choke", &F.Choke, 1, 14, "%d ticks");
				ImGui::SetItemTooltip("Maximum number of commands held back before one is sent.");

				static const char* Triggers[] = { "Always", "Standing", "Moving", "In the air" };
				UI::Combo("Trigger##FakeLag", &F.Trigger, Triggers, IM_ARRAYSIZE(Triggers));


				UI::Toggle("Send on attack / use", &F.SendOnAttack);
				ImGui::SetItemTooltip("Sends held commands right away when you shoot, scope, knife or use something, and for a moment after you switch weapons, reload, jump or land.\nTurn it off if you want the delay everywhere. Keeps animations from restarting and the player from snapping.");
			}
			ImGui::EndDisabled();

			auto& D = GetConfig()->FakeDuck;
			UI::Section("Fake duck");
			UI::Toggle("Fake duck", &D.Enabled, &D.Bind);
			ImGui::SetItemTooltip("While active: chokes 14 commands and sends them as one batch. In every batch you stand up once (the command that can shoot)\nand crouch for the rest, so others see you crouched while your shots leave from standing height.\nOnly on the ground, and it overrides fake lag.");

			ImGui::BeginDisabled(!D.Enabled);
			{
				UI::Toggle("Keep view at standing height", &D.FixView);
				ImGui::SetItemTooltip("Your camera stays where your eyes are when you shoot instead of going up and down.");
				UI::Toggle("Shoot at the top only", &D.ShootAtTop);
				ImGui::SetItemTooltip("Shots only go out on the batch's standing command (one per batch, about 4 a second at 64 tick).\nWithout it, a shot on any other command leaves from crouched height.");
			}
			ImGui::EndDisabled();

		}

		if (SelectedTab == 2)
		{
			auto& S = GetConfig()->Movement;

			UI::Toggle("Bunny hop", &S.BunnyHop, &S.BunnyHopBind);
			UI::Toggle("Edge jump", &S.EdgeJump, &S.EdgeJumpBind);
			UI::Toggle("Fast ladder", &S.FastLadder, &S.FastLadderBind);
			UI::Toggle("Ladder bounce", &S.LadderBounce, &S.LadderBounceBind);
			UI::Toggle("Quick stop", &S.QuickStop, &S.QuickStopBind);
			UI::Toggle("Infinite duck", &S.InfiniteDuck, &S.InfiniteDuckBind);
			ImGui::SetItemTooltip("No slowdown from spamming duck: you can crouch / stand as fast as you like.");

			static const char* StrafeModes[] = { "Off", "View angles", "Directional" };
			ImGui::Combo("Auto strafe", &S.AutoStrafe, StrafeModes, IM_ARRAYSIZE(StrafeModes));
			Keybinds::AttachFeature(&S.AutoStrafeBind, "Auto strafe");
			ImGui::SetItemTooltip("View angles: strafes the way you turn the mouse.\nDirectional: gains speed towards where W/A/S/D point (forward with no key), no mouse needed.");
			ImGui::BeginDisabled(S.AutoStrafe == 0);
			UI::Toggle("Stop on Shift", &S.StrafeStopOnShift);
			ImGui::SetItemTooltip("Holding Shift (walk) pauses the auto strafer.");
			ImGui::EndDisabled();

			auto& Q = GetConfig()->QuickPeek;
			UI::Section("Quick peek assist");
			UI::Toggle("Quick peek", &Q.Enabled, &Q.Bind);
			ImGui::SetItemTooltip("Turn it on (hold / toggle the key) where you stand, peek, and after you shoot it walks you back to that spot.");
			ImGui::SameLine(200.f);
			ImGui::ColorEdit4("##QuickPeekColor", Q.Color, ColorFlags);

			ImGui::BeginDisabled(!Q.Enabled);
			{
				UI::Toggle("Return when keys released", &Q.ReturnOnRelease);
				ImGui::SetItemTooltip("Also walks back as soon as you let go of W/A/S/D, without shooting.");
				UI::Toggle("Draw spot", &Q.Draw);
			}
			ImGui::EndDisabled();

		}

		if (SelectedTab == 3)
		{
			auto& S = GetConfig()->ESP;

			UI::Toggle("ESP", &S.Enabled, &S.Bind);

			ImGui::BeginDisabled(!S.Enabled);
			{
				UI::Toggle("Teammates", &S.Teammates);
				ImGui::SetItemTooltip("Off: only enemies are drawn.");
				UI::Toggle("Box", &S.Box);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##BoxColor", S.BoxColor, ColorFlags);

				UI::Toggle("Snaplines", &S.Snaplines);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##SnaplineColor", S.SnaplineColor, ColorFlags);

				UI::Toggle("Health bar", &S.HealthBar);

				UI::Toggle("Weapon icon", &S.WeaponIcon);
				ImGui::SetItemTooltip("The kill feed icon of the gun they hold, under the box (from the game's own files).");
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##WeaponIconColor", S.WeaponIconColor, ColorFlags);

				UI::Toggle("Bomb carrier", &S.BombCarrier);
				ImGui::SetItemTooltip("A C4 icon next to whoever has the bomb.");
			}
			ImGui::EndDisabled();

			// ---------------- bomb
			{
				auto& B = S.Bomb;
				UI::Section("Bomb");
				UI::Toggle("Bomb ESP", &B.Enabled, &B.Bind);
				ImGui::SetItemTooltip("The planted bomb (site, time left, who is defusing and if they make it) and the dropped bomb.");
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##BombColor", B.Color, ColorFlags);
				ImGui::BeginDisabled(!B.Enabled);
				UI::Toggle("Timer bar", &B.Timer);
				ImGui::SetItemTooltip("Top of the screen while the bomb ticks: time left, the defuse, and your damage.");
				ImGui::SameLine(200.f);
				UI::Toggle("Bomb damage", &B.Damage);
				ImGui::SetItemTooltip("What the explosion would do to you where you stand (armor counted).\nAssumes the usual 500 bomb damage; a few maps set their own.");
				ImGui::EndDisabled();
			}

			// ---------------- glow
			{
				auto& G = GetConfig()->Glow;

				UI::Section("Glow");
				UI::Toggle("Glow", &G.Enabled, &G.Bind);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##GlowColor", G.Color, ColorFlags);

				ImGui::BeginDisabled(!G.Enabled);
				{
					UI::Toggle("Teammates##Glow", &G.Teammates);
					ImGui::SameLine(200.f);
					ImGui::ColorEdit4("##GlowTeamColor", G.TeamColor, ColorFlags);

					static constexpr const char* Styles[] = { "Outline", "Rim", "Edge", "Edge pulse" };
					UI::Combo("Style", &G.Style, Styles, IM_ARRAYSIZE(Styles));
					UI::Toggle("Only behind walls", &G.OnlyBehindWalls);
				}
				ImGui::EndDisabled();
			}

			// ---------------- chams
			{
				auto& C = GetConfig()->Chams;

				UI::Section("Chams");
				UI::Toggle("Chams", &C.Enabled, &C.Bind);

				ImGui::BeginDisabled(!C.Enabled);
				{
					UI::Toggle("Teammates##Chams", &C.Teammates);

					auto Layer = [&](const char* Name, Config::ChamsLayer& L)
					{
						ImGui::PushID(Name);
						UI::Toggle(Name, &L.Enabled);
						ImGui::SameLine(200.f);
						ImGui::ColorEdit4("##Color", L.Color, ColorFlags);

						ImGui::BeginDisabled(!L.Enabled);
						ImGui::Indent();
						UI::Combo("Material", &L.Material, ChamsMaterialNames, ChamsMaterialCount);
						UI::Toggle("Wireframe", &L.Wireframe);
						ImGui::Unindent();
						ImGui::EndDisabled();
						ImGui::PopID();
					};

					Layer("Behind walls", C.Hidden);
					Layer("Visible", C.Visible);
					ImGui::SetItemTooltip("Off = the player's normal textures.");
					Layer("Overlay", C.Overlay);
					ImGui::SetItemTooltip("Drawn on top of the visible layer (or the normal textures).");
				}
				ImGui::EndDisabled();
			}

			{
				auto& R = GetConfig()->Removals;
				UI::Section("Removals");
				UI::Toggle("No flash", &R.Flash, &R.FlashBind);
				UI::Toggle("No smoke", &R.Smoke, &R.SmokeBind);
				ImGui::SetItemTooltip("Hides smoke particles and the grey screen inside a smoke.");
				UI::Toggle("No scope overlay", &R.Scope, &R.ScopeBind);
				ImGui::SetItemTooltip("Removes the black sniper scope and its blur.");
				UI::Toggle("No visual recoil", &R.VisualRecoil, &R.VisualRecoilBind);
				ImGui::SetItemTooltip("Your screen doesn't kick when you shoot or get hit. Spray still goes where it goes.");
				ImGui::BeginDisabled(!R.Scope);
				UI::Toggle("Scope lines", &R.ScopeLines);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##ScopeLineColor", R.ScopeLineColor, ColorFlags);
				ImGui::EndDisabled();
			}

			{
				auto& W = GetConfig()->World;
				UI::Section("World");
				UI::Toggle("World visuals", &W.Enabled, &W.Bind);
				ImGui::SetItemTooltip("Changes how the map is drawn (colour and opacity of world, props and sky).");
				ImGui::BeginDisabled(!W.Enabled);
				UI::Toggle("Night mode", &W.Night);
				ImGui::SameLine(200.f);
				ImGui::SetNextItemWidth(160.f);
				UI::SliderFloat("##NightAmount", &W.NightAmount, 0.f, 1.f, "darkness %.2f");
				UI::Toggle("Darken props too", &W.Props);
				UI::Toggle("World tint", &W.Tint);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##WorldTint", W.TintColor, ColorFlags);
				UI::Toggle("Sky colour", &W.Sky);
				ImGui::SameLine(200.f);
				ImGui::ColorEdit4("##SkyColor", W.SkyColor, ColorFlags);
				UI::SliderFloat("Prop opacity", &W.PropAlpha, 0.05f, 1.f, "%.2f");
				UI::SliderFloat("Wall opacity", &W.WallAlpha, 0.05f, 1.f, "%.2f");
				ImGui::SetItemTooltip("Below 1 the map's walls and floors turn see-through.");
				ImGui::EndDisabled();
			}

			{
				auto& F = GetConfig()->FovChanger;
				UI::Section("FOV");
				UI::Toggle("FOV changer", &F.Enabled, &F.Bind);
				ImGui::SetItemTooltip("Changes the first-person camera FOV. The viewmodel follows it.");

				ImGui::BeginDisabled(!F.Enabled);
				{
					UI::SliderFloat("FOV##FovChanger", &F.Fov, 40.f, 160.f, "%.0f deg");
					ImGui::BeginDisabled(F.OverrideZoom);
					UI::Toggle("Ignore while scoped", &F.IgnoreScoped);
					ImGui::SetItemTooltip("Leaves the sniper zoom FOV alone while you are scoped in.");
					ImGui::EndDisabled();
				}
				ImGui::EndDisabled();

				UI::Toggle("Override zoom", &F.OverrideZoom);
				ImGui::SetItemTooltip("Your own zoom for the 1st and 2nd scope level, as a share of your FOV (FOV changer's, or the game's).\n100%% = no zoom. Works with the FOV changer off too. Mouse sensitivity still follows the game's zoom.");
				ImGui::BeginDisabled(!F.OverrideZoom);
				{
					UI::SliderFloat("1st zoom", &F.ZoomScale1, 0.05f, 1.f, "%.2fx FOV");
					UI::SliderFloat("2nd zoom", &F.ZoomScale2, 0.05f, 1.f, "%.2fx FOV");
				}
				ImGui::EndDisabled();
			}

		}

		if (SelectedTab == 4)
		{
			GetSkinChanger()->DrawMenu();
		}

		if (SelectedTab == 5)
		{
			{
				auto& T = GetConfig()->Thirdperson;
				UI::Section("Thirdperson");
				UI::Toggle("Enabled##Thirdperson", &T.Enabled, &T.Bind);
				ImGui::BeginDisabled(!T.Enabled);
				{
					UI::SliderFloat("Distance##Thirdperson", &T.Distance, 50.f, 300.f, "%.0f");
				}
				ImGui::EndDisabled();
				UI::Section("Other");
			}

			auto& S = GetConfig()->Misc;

			UI::Toggle("Health shot effect on kill", &S.KillHealthShotEffect);

			UI::Toggle("Auto defuse", &S.AutoDefuse, &S.AutoDefuseBind);
			ImGui::SetItemTooltip("CT: holds use on the planted bomb once you are in reach (62 units), aiming at it in the command only,\nso your screen doesn't move. While defusing, shots inside the defuse cone keep their own angles.");
			ImGui::SameLine(200.f);
			ImGui::BeginDisabled(!S.AutoDefuse);
			UI::Toggle("Only if in time", &S.DefuseOnlyInTime);
			ImGui::SetItemTooltip("Only starts when the defuse (5 s with a kit, 10 s without) can finish before the bomb goes off.");
			ImGui::EndDisabled();

			UI::Toggle("Bullet tracers", &S.BulletTracers, &S.BulletTracersBind);
			ImGui::SameLine(200.f);
			ImGui::ColorEdit4("##TracerColor", S.TracerColor, ColorFlags);

			UI::Section("Auto buy");
			UI::Toggle("Auto buy", &S.AutoBuy);
			ImGui::SetItemTooltip("Buys at the start of every round (freeze time). Needs the buy zone and the money.");
			ImGui::BeginDisabled(!S.AutoBuy);
			static const char* Primaries[] = { "None", "AWP", "SSG 08", "Auto sniper", "AK-47 / M4A4", "SG 553 / AUG" };
			UI::Combo("Primary", &S.BuyPrimary, Primaries, IM_ARRAYSIZE(Primaries));
			static const char* Secondaries[] = { "None", "Desert Eagle", "Dual Berettas", "P250", "Tec-9 / Five-SeveN" };
			UI::Combo("Secondary", &S.BuySecondary, Secondaries, IM_ARRAYSIZE(Secondaries));
			{
				// utility: one dropdown, tick as many as you want (each is still its own config value)
				struct Item { const char* Name; bool* Value; };
				const Item Items[] = { { "Armor", &S.BuyArmor }, { "Defuser", &S.BuyDefuser }, { "Zeus", &S.BuyTaser },
					{ "HE grenade", &S.BuyHE }, { "Molotov", &S.BuyMolotov }, { "Smoke", &S.BuySmoke }, { "Flash", &S.BuyFlash } };

				std::string Preview;
				for (const Item& It : Items)
					if (*It.Value) Preview += Preview.empty() ? It.Name : std::string(", ") + It.Name;
				if (Preview.empty()) Preview = "None";

				if (ImGui::BeginCombo("Utility", Preview.c_str()))
				{
					for (const Item& It : Items)
						ImGui::Selectable(It.Name, It.Value, ImGuiSelectableFlags_DontClosePopups);
					ImGui::EndCombo();
				}
				ImGui::SetItemTooltip("Click to tick / untick; the list stays open so you can pick several.");
			}
			ImGui::EndDisabled();

		}

		if (SelectedTab == 6)
		{
			auto& S = GetConfig()->NadePred;

			UI::Toggle("Nade prediction", &S.Enabled, &S.Bind);

			ImGui::BeginDisabled(!S.Enabled);
			{
				UI::Toggle("Keep path after throw", &S.KeepAfterThrow);
				UI::Toggle("Only with pin pulled", &S.OnlyPinPulled);
				ImGui::SetItemTooltip("Draw the path only once you pull the pin. Off: whenever you hold a nade.");
				UI::Toggle("Enemy nades", &S.EnemyNades);
				ImGui::SetItemTooltip("Draws where enemies' nades in the air will go and go off.");
				ImGui::SameLine();
				ImGui::ColorEdit4("##EnemyNadeColor", S.EnemyColor, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);

				ImGui::BeginDisabled(!S.KeepAfterThrow);
				UI::SliderFloat("Erase delay", &S.TrailDelay, 0.f, 2.f, "%.2f s");
				ImGui::EndDisabled();

				UI::Toggle("Show bounces", &S.ShowBounces);

				ImGui::Separator();

				ImGui::ColorEdit4("Path", S.PathColor, ColorFlags);
				ImGui::ColorEdit4("Bounce", S.BounceColor, ColorFlags);
				ImGui::ColorEdit4("Detonation", S.DetonateColor, ColorFlags);

				UI::Section("Throwing");
				UI::Toggle("Straight throw", &S.StraightThrow, &S.StraightThrowBind);
				ImGui::SetItemTooltip("Cancels the sideways drift from strafing, so the nade flies where you aim.");

				UI::Section("Auto release");
				auto& A = S.AutoRelease;
				UI::Toggle("Enabled##AutoRelease", &A.Enabled, &A.Bind);
				ImGui::SetItemTooltip("While you hold a nade, lets go as soon as one of the checked results is predicted.");

				ImGui::BeginDisabled(!A.Enabled);
				{
					UI::Toggle("Only with pin pulled##AutoRelease", &A.OnlyPinPulled);
					ImGui::SetItemTooltip("On: only lets go of a nade you are holding back.\nOff: just have the nade out; it pulls the pin and throws by itself when the result is good.");
					UI::Toggle("HE damage", &A.Damage);
					ImGui::BeginDisabled(!A.Damage);
					UI::SliderInt("Min damage", &A.MinDamage, 1, 100);
					UI::Toggle("Or lethal", &A.Lethal);
					ImGui::EndDisabled();

					UI::Toggle("Flash enemy", &A.Flash);
					ImGui::BeginDisabled(!A.Flash);
					UI::SliderFloat("Min blind time", &A.MinFlashTime, 0.5f, 5.f, "%.1f s");
					ImGui::EndDisabled();

					UI::Toggle("Smoke puts out molotov", &A.Extinguish);

					UI::Toggle("Molotov near enemy", &A.Distance);
					ImGui::SetItemTooltip("Molotov / incendiary: lets go once it is predicted to burn this close to an enemy.");
					ImGui::BeginDisabled(!A.Distance);
					UI::SliderFloat("Max distance", &A.MaxDistance, 16.f, 500.f, "%.0f u");
					ImGui::EndDisabled();
				}
				ImGui::EndDisabled();
			}
			ImGui::EndDisabled();

		}

		if (SelectedTab == 7)
		{
			DrawConfigTab();
		}

		if (SelectedTab == 8)
		{
			ImGui::TextUnformatted("INSERT  toggle this menu");
			ImGui::TextUnformatted("END     unload");
			ImGui::Spacing();
			ImGui::TextUnformatted("Right-click a feature's switch to give it a key:");
			ImGui::TextDisabled("Always on / Hold / Toggle / Hold off. The switch must be on too.\nThe key shows after the switch, blue while it is active.");
			ImGui::Spacing();
			ImGui::TextUnformatted("Right-click any other switch, list or slider to bind a key to it.");
			ImGui::TextDisabled("On / off: toggle, hold, or hold off.\nLists and sliders: switch to / hold a value, or cycle the list.\nBinds are saved in your config and don't fire while this menu is open.");
		}

	}

	ImGui::EndChild();
	ImGui::End();
}
