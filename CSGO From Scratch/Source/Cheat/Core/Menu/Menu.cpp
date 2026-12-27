#include "Menu.h"

#include <d3d9.h>

#include <ImGui/imgui.h>
#include <ImGui/imgui_impl_dx9.h>
#include <ImGui/imgui_impl_win32.h>

#include <Core/Config/Config.h>
#include <Core/Config/ConfigFile.h>
#include <Features/Aim/ShotLog.h>
#include <Features/Visuals/Visuals.h>
#include <Features/Visuals/WorldVisuals.h>
#include <Core/Config/Keybinds.h>
#include <Features/Visuals/Chams.h>
#include <Features/AntiAim/AntiAim.h>
#include <Features/Misc/Misc.h>
#include <Features/Skins/SkinChanger.h>
#include "Widgets.h"
#include <Core/Assets/GameAssets.h>

#include <array>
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

	void DrawSkyboxPicker(std::string& Selection)
	{
		GameAssets::Start();
		const bool IndexFinished = GameAssets::Ready() || GameAssets::Failed();
		if (!ImGui::BeginCombo("Skybox", Selection.empty() ? "Map default" : Selection.c_str())) return;

		if (ImGui::Selectable("Map default", Selection.empty())) Selection.clear();
		if (Selection.empty()) ImGui::SetItemDefaultFocus();
		if (IndexFinished)
		{
			static const auto Names = GameAssets::Skyboxes();
			for (const auto& Name : Names)
			{
				if (ImGui::Selectable(Name.c_str(), Selection == Name)) Selection = Name;
				if (Selection == Name) ImGui::SetItemDefaultFocus();
			}
			if (Names.empty()) ImGui::TextDisabled("No skyboxes found");
		}
		else
			ImGui::TextDisabled("Loading skyboxes...");
		ImGui::EndCombo();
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
	{
		Draw();
		GetWorldVisuals()->SetSkyboxSelection(GetConfig()->World.SkyboxName);
	}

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

			UI::Toggle("Trigger bot", &S.TriggerBot.Enabled, &S.TriggerBot.Bind);
			UI::Options("Trigger bot", [&]
			{
				UI::Toggle("Auto stop", &S.TriggerBot.AutoStop);
				UI::Toggle("Auto scope", &S.TriggerBot.AutoScope);
			});
			UI::Toggle("Recoil control", &S.RecoilControl);

			UI::Toggle("Backtrack", &S.Backtrack.Enabled, &S.Backtrack.Bind);
			ImGui::SetItemTooltip("When you shoot, hits the enemy where they were a few ticks ago if that is closer to your crosshair. The trigger bot also fires at these old positions.");
			UI::Options("Backtrack", [&]
			{
				UI::SliderFloat("Max time", &S.Backtrack.MaxTime, 0.f, 0.4f, "%.3f s");
				UI::Toggle("Draw records", &S.Backtrack.Draw);
				UI::Options("Draw records", [&]
				{
					ImGui::ColorEdit4("Color", S.Backtrack.Color, ColorFlags);
				});
			});

			ImGui::Separator();
			auto& R = S.Rage;
			UI::Toggle("Ragebot", &R.Enabled, &R.Bind);
			ImGui::SetItemTooltip("Finds the best spot on every enemy (through walls too), aims at it and shoots. With backtrack on it tries every valid historical position and falls back when hit chance fails.");
			UI::Toggle("Silent", &R.Silent);
			ImGui::SameLine(200.f);
			UI::Toggle("Auto fire", &R.AutoFire);

			static const char* TargetModes[] = { "Closest to crosshair", "Most damage", "Lowest health" };
			UI::Combo("Target", &R.Target, TargetModes, IM_ARRAYSIZE(TargetModes));
			UI::MultiCombo("Hitboxes", {
				{ "Head", &R.Head }, { "Chest", &R.Chest }, { "Stomach", &R.Stomach },
				{ "Arms", &R.Arms }, { "Legs", &R.Legs }, { "Feet", &R.Feet },
			});
			UI::Toggle("Show aim point", &R.ShowAim);
			ImGui::SetItemTooltip("Red marks the aim point. Orange marks a target found by scope ahead.");
			UI::Toggle("Show multipoints", &R.ShowPoints);
			ImGui::SetItemTooltip("Draws the hitbox points scanned by the ragebot.");
			UI::Options("Multipoints", [&]
			{
				UI::SliderFloat("Head scale", &R.HeadScale, 0.f, 0.95f, "%.2f");
				ImGui::SetItemTooltip("Multipoint: how far towards the edge of the hitbox extra points go. 0 = centre only.");
				UI::SliderFloat("Body scale", &R.BodyScale, 0.f, 0.95f, "%.2f");
				ImGui::ColorEdit4("Point color", R.PointColor, ColorFlags);
			});

			UI::Toggle("Auto wall", &R.AutoWall);
			UI::Options("Auto wall", [&]
			{
				UI::SliderInt("Min damage (wall)", &R.MinDamageWall, 1, 120);
			});
			UI::SliderInt("Min damage", &R.MinDamage, 1, 120);
			UI::Toggle("Lethal override", &R.LethalOverride);
			ImGui::SetItemTooltip("Shoot whenever the damage kills, even below min damage.");
			ImGui::SameLine(200.f);
			UI::Toggle("Prefer body", &R.PreferBody);
			ImGui::SetItemTooltip("If a body shot kills, take it over a head shot.");

			UI::SliderInt("Hit chance", &R.HitChance, 0, 100, "%d%%");
			UI::Options("Hit chance", [&]
			{
				UI::SliderInt("Samples", &R.HitChanceSamples, 16, 256);
				UI::Toggle("Hit chance needs damage", &R.HitChanceDamage);
				ImGui::SetItemTooltip("A sampled shot must also meet the minimum damage to count as a hit.");
			});

			UI::Toggle("Shot log", &R.ShotLog);
			ImGui::SetItemTooltip("Shows each ragebot shot, whether it hit, and why it missed.");
			UI::Options("Shot log", [&]
			{
				UI::Toggle("Console: only KING", &R.ConsoleOnlyLogs);
				ImGui::SetItemTooltip("Filters the game console to KING messages while enabled.");
			});

			UI::Toggle("Auto stop", &R.AutoStop);
			UI::Options("Auto stop", [&]
			{
				static const char* StopModes[] = { "Full stop", "Slow walk", "Accuracy stop" };
				UI::Combo("Mode", &R.AutoStopMode, StopModes, IM_ARRAYSIZE(StopModes));
				ImGui::SetItemTooltip("Full stop brakes to a standstill.\nSlow walk uses your chosen speed.\nAccuracy stop brakes to the weapon's accurate movement speed.");
				if (R.AutoStopMode == Config::RageStopSlowWalk)
				{
					UI::SliderInt("Slow walk speed", &R.SlowWalkSpeed, 10, 25, "%d%%");
					ImGui::SetItemTooltip("Percentage of the weapon's movement speed.");
				}
				UI::Toggle("Air auto stop", &R.AirAutoStop);
				ImGui::SetItemTooltip("Brakes in the air if stopping horizontal movement is predicted to meet your hit chance.");
			});

			UI::Toggle("Auto scope", &R.AutoScope);
			UI::Options("Auto scope", [&]
			{
				UI::SliderFloat("Scope ahead", &R.ScopeAhead, 0.f, 0.5f, "%.2f s");
				ImGui::SetItemTooltip("Scans from where your eye will be this far ahead. 0 uses your current position.");
			});
		}

		if (SelectedTab == 1)
		{
			auto& S = GetConfig()->AntiAim;
			UI::Toggle("Anti-aim", &S.Enabled, &S.Bind);
			ImGui::SetItemTooltip("Turns the angles the server gets away from where you look. Your screen doesn't move. Off while shooting, knifing, using, throwing and on ladders.");
			static const char* Pitches[] = { "Off", "Down", "Up", "Zero", "Jitter" };
			UI::Combo("Pitch", &S.Pitch, Pitches, IM_ARRAYSIZE(Pitches));

			static const char* Bases[] = { "View angles", "At targets" };
			UI::Combo("Yaw base", &S.YawBase, Bases, IM_ARRAYSIZE(Bases));
			ImGui::SetItemTooltip("At targets: the yaw is relative to the enemy closest to your crosshair.");

			static const char* Yaws[] = { "Off", "Backward", "Spin", "Jitter", "Sideways" };
			UI::Combo("Yaw", &S.Yaw, Yaws, IM_ARRAYSIZE(Yaws));
			UI::Options("Yaw", [&]
			{
				UI::SliderFloat("Yaw offset", &S.YawOffset, -180.f, 180.f, "%.0f deg");
				ImGui::BeginDisabled(S.Yaw != 3);
				static const char* JitterPatterns[] = { "Two-way", "Three-way", "Random" };
				UI::Combo("Jitter pattern", &S.JitterPattern, JitterPatterns, IM_ARRAYSIZE(JitterPatterns));
				UI::SliderFloat("Jitter range", &S.JitterRange, 0.f, 180.f, "%.0f deg");
				ImGui::SetItemTooltip("Total yaw spread around the backward angle.");
				UI::SliderInt("Jitter interval", &S.JitterInterval, 1, MaxJitterInterval, "%d ticks");
				ImGui::SetItemTooltip("How many command ticks each angle is held.");
				ImGui::EndDisabled();
				ImGui::BeginDisabled(S.Yaw != 2);
				UI::SliderFloat("Spin speed", &S.SpinSpeed, -60.f, 60.f, "%.0f deg/tick");
				ImGui::EndDisabled();
			});

			static const char* Sides[] = { "none", "left", "right", "back" };
			ImGui::Text("Manual side: %s", Sides[GetAntiAim()->GetManualSide()]);
			ImGui::SetItemTooltip("Press a manual key to face that way; press it again to go back to the yaw above.");
			KeyRow("Manual left", "##ManualLeft", &S.ManualLeft, "None");
			KeyRow("Manual right", "##ManualRight", &S.ManualRight, "None");
			KeyRow("Manual back", "##ManualBack", &S.ManualBack, "None");

			ImGui::Separator();
			auto& F = GetConfig()->FakeLag;
			UI::Toggle("Fake lag", &F.Enabled, &F.Bind);
			ImGui::SetItemTooltip("Holds your commands back for a few ticks, then sends them together. The server sees you freeze for that time.");
			UI::Options("Fake lag", [&]
			{
				static const char* Modes[] = { "Static", "Adaptive", "Random" };
				UI::Combo("Mode", &F.Mode, Modes, IM_ARRAYSIZE(Modes));
				ImGui::SetItemTooltip("Static: the same delay every cycle.\nAdaptive: more delay the faster you move.\nRandom: a random delay up to the limit each cycle.");
				UI::SliderInt("Choke", &F.Choke, 1, 14, "%d ticks");
				ImGui::SetItemTooltip("Maximum number of commands held back before one is sent.");
				static const char* Triggers[] = { "Always", "Standing", "Moving", "In the air" };
				UI::Combo("Trigger", &F.Trigger, Triggers, IM_ARRAYSIZE(Triggers));
				UI::Toggle("Send on attack / use", &F.SendOnAttack);
				ImGui::SetItemTooltip("Sends held commands right away when you shoot, scope, knife or use something, and briefly after changing weapons, reloading, jumping or landing.");
			});

			auto& D = GetConfig()->FakeDuck;
			UI::Toggle("Fake duck", &D.Enabled, &D.Bind);
			ImGui::SetItemTooltip("Applies only on the ground and overrides fake lag. Batches crouched commands with one standing command for shooting.");
			UI::Options("Fake duck", [&]
			{
				UI::Toggle("Keep view at standing height", &D.FixView);
				ImGui::SetItemTooltip("Your camera stays where your eyes are when you shoot instead of going up and down.");
				UI::Toggle("Shoot at the top only", &D.ShootAtTop);
				ImGui::SetItemTooltip("Shots only go out on the batch's standing command.");
			});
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
			UI::Options("Auto strafe", [&]
			{
				UI::Toggle("Stop on Shift", &S.StrafeStopOnShift);
				ImGui::SetItemTooltip("Holding Shift (walk) pauses the auto strafer.");
			});

			auto& Q = GetConfig()->QuickPeek;
			UI::Toggle("Quick peek", &Q.Enabled, &Q.Bind);
			ImGui::SetItemTooltip("Turn it on (hold / toggle the key) where you stand, peek, and after you shoot it walks you back to that spot.");
			UI::Options("Quick peek", [&]
			{
				UI::Toggle("Return when keys released", &Q.ReturnOnRelease);
				ImGui::SetItemTooltip("Also walks back as soon as you let go of W/A/S/D, without shooting.");
				UI::Toggle("Draw spot", &Q.Draw);
				UI::Options("Draw spot", [&]
				{
					ImGui::ColorEdit4("Color", Q.Color, ColorFlags);
				});
			});
		}

		if (SelectedTab == 3)
		{
			auto& S = GetConfig()->ESP;
			UI::Toggle("ESP", &S.Enabled, &S.Bind);
			UI::Options("ESP", [&]
			{
				auto ColoredToggle = [&](const char* Label, bool& Enabled, float* Color)
				{
					UI::Toggle(Label, &Enabled);
					UI::Options(Label, [&]
					{
						ImGui::ColorEdit4("Color", Color, ColorFlags);
					});
				};

				UI::Toggle("Teammates", &S.Teammates);
				ImGui::SetItemTooltip("Off: only enemies are drawn.");
				ColoredToggle("Box", S.Box, S.BoxColor);
				ColoredToggle("Snaplines", S.Snaplines, S.SnaplineColor);
				UI::Toggle("Health bar", &S.HealthBar);
				ColoredToggle("Weapon icon", S.WeaponIcon, S.WeaponIconColor);
				UI::Toggle("Bomb carrier", &S.BombCarrier);
				ImGui::SetItemTooltip("A C4 icon next to whoever has the bomb.");
			});

			auto& B = S.Bomb;
			UI::Toggle("Bomb ESP", &B.Enabled, &B.Bind);
			ImGui::SetItemTooltip("The planted bomb (site, time left, who is defusing and if they make it) and the dropped bomb.");
			UI::Options("Bomb ESP", [&]
			{
				ImGui::ColorEdit4("Color", B.Color, ColorFlags);
				UI::Toggle("Timer bar", &B.Timer);
				ImGui::SetItemTooltip("Top of the screen while the bomb ticks: time left, the defuse, and your damage.");
				UI::Toggle("Bomb damage", &B.Damage);
				ImGui::SetItemTooltip("What the explosion would do to you where you stand (armor counted).\nAssumes the usual 500 bomb damage; a few maps set their own.");
			});

			auto& G = GetConfig()->Glow;
			UI::Toggle("Glow", &G.Enabled, &G.Bind);
			UI::Options("Glow", [&]
			{
				ImGui::ColorEdit4("Enemy color", G.Color, ColorFlags);
				UI::Toggle("Teammates", &G.Teammates);
				UI::Options("Teammate glow", [&]
				{
					ImGui::ColorEdit4("Color", G.TeamColor, ColorFlags);
				});
				static constexpr const char* Styles[] = { "Outline", "Rim", "Edge", "Edge pulse" };
				UI::Combo("Style", &G.Style, Styles, IM_ARRAYSIZE(Styles));
				UI::Toggle("Only behind walls", &G.OnlyBehindWalls);
			});

			auto& C = GetConfig()->Chams;
			UI::Toggle("Chams", &C.Enabled, &C.Bind);
			UI::Options("Chams", [&]
			{
				UI::Toggle("Teammates", &C.Teammates);
				auto Layer = [&](const char* Name, Config::ChamsLayer& L, const char* Hint)
				{
					UI::Toggle(Name, &L.Enabled);
					ImGui::SetItemTooltip("%s", Hint);
					UI::Options(Name, [&]
					{
						UI::Combo("Material", &L.Material, ChamsMaterialNames, ChamsMaterialCount);
						ImGui::ColorEdit4("Color", L.Color, ColorFlags);
						UI::Toggle("Wireframe", &L.Wireframe);
					});
				};
				Layer("Behind walls", C.Hidden, "Uses the scene's occlusion setting while active.");
				Layer("Visible", C.Visible, "Off = the player's normal textures.");
				Layer("Overlay", C.Overlay, "Drawn on top of the visible layer (or the normal textures).");
			});

			UI::Section("Removals");
			auto& R = GetConfig()->Removals;
			UI::Toggle("No flash", &R.Flash, &R.FlashBind);
			UI::Toggle("No smoke", &R.Smoke, &R.SmokeBind);
			ImGui::SetItemTooltip("Hides smoke particles and the grey screen inside a smoke.");
			UI::Toggle("No scope overlay", &R.Scope, &R.ScopeBind);
			ImGui::SetItemTooltip("Removes the black sniper scope and its blur.");
			UI::Options("No scope overlay", [&]
			{
				UI::Toggle("Scope lines", &R.ScopeLines);
				ImGui::ColorEdit4("Line color", R.ScopeLineColor, ColorFlags);
			});
			UI::Toggle("No visual recoil", &R.VisualRecoil, &R.VisualRecoilBind);
			ImGui::SetItemTooltip("Your screen doesn't kick when you shoot or get hit. Spray still goes where it goes.");

			UI::Section("World and camera");
			auto& W = GetConfig()->World;
			DrawSkyboxPicker(W.SkyboxName);
			if (!W.SkyboxName.empty() && GetWorldVisuals()->IsSkyboxUnavailable())
				ImGui::TextDisabled("Skybox unavailable. Using map default.");

			auto& Gear = S.DroppedGear;
			UI::Toggle("Dropped gear labels", &Gear.Enabled, &Gear.Bind);
			ImGui::SetItemTooltip("Marks nearby dropped weapons and defuse kits.");
			UI::Options("Dropped gear labels", [&]
			{
				UI::SliderInt("Range", &Gear.Range, 200, 2500, "%d u");
				UI::SliderInt("Label limit", &Gear.LabelLimit, 1, 16);
				ImGui::ColorEdit4("Color", Gear.Color, ColorFlags);
			});

			UI::Toggle("World visuals", &W.Enabled, &W.Bind);
			ImGui::SetItemTooltip("Changes how the map is drawn (colour and opacity of world, props and sky).");
			UI::Options("World visuals", [&]
			{
				UI::Toggle("Night mode", &W.Night);
				UI::Options("Night mode", [&]
				{
					UI::SliderFloat("Darkness", &W.NightAmount, 0.f, 1.f, "%.2f");
				});
				UI::Toggle("Darken props too", &W.Props);
				UI::Toggle("World tint", &W.Tint);
				UI::Options("World tint", [&]
				{
					ImGui::ColorEdit4("Color", W.TintColor, ColorFlags);
				});
				UI::Toggle("Sky colour", &W.Sky);
				UI::Options("Sky colour", [&]
				{
					ImGui::ColorEdit4("Color", W.SkyColor, ColorFlags);
					UI::Toggle("Tint replacement skybox", &W.TintReplacementSkybox);
				});
				UI::SliderFloat("Prop opacity", &W.PropAlpha, 0.05f, 1.f, "%.2f");
				UI::SliderFloat("Wall opacity", &W.WallAlpha, 0.05f, 1.f, "%.2f");
				ImGui::SetItemTooltip("Below 1 the map's walls and floors turn see-through.");
			});

			auto& Weather = GetConfig()->Weather;
			UI::Toggle("Weather", &Weather.Enabled, &Weather.Bind);
			ImGui::SetItemTooltip("Particle weather: rain, snow or a thunderstorm.");
			UI::Options("Weather", [&]
			{
				static const char* Types[] = { "Particle rain", "Particle snow", "Thunderstorm" };
				UI::Combo("Type", &Weather.Type, Types, IM_ARRAYSIZE(Types));
				UI::SliderFloat("Density", &Weather.Density, 0.25f, 3.f, "%.2fx");
				if (Weather.Type == 2)
					UI::SliderInt("Lightning frequency", &Weather.LightningFrequency, 1, 10);
				UI::Toggle("Lightning on kill", &Weather.LightningOnKill);
				ImGui::SetItemTooltip("Strikes enemies you kill. Can run while Weather is off.");
				if (Weather.Type != 1 || Weather.LightningOnKill)
					UI::SliderFloat("Weather volume", &Weather.Volume, 0.f, 1.f, "%.2f");
			});

			auto& F = GetConfig()->FovChanger;
			UI::Toggle("FOV changer", &F.Enabled, &F.Bind);
			ImGui::SetItemTooltip("Changes the first-person camera FOV. The viewmodel follows it.");
			UI::Options("FOV changer", [&]
			{
				UI::SliderFloat("FOV", &F.Fov, 40.f, 160.f, "%.0f deg");
				ImGui::BeginDisabled(F.OverrideZoom);
				UI::Toggle("Ignore while scoped", &F.IgnoreScoped);
				ImGui::SetItemTooltip("Leaves the sniper zoom FOV alone while you are scoped in.");
				ImGui::EndDisabled();
			});
			UI::Toggle("Override zoom", &F.OverrideZoom);
			ImGui::SetItemTooltip("Sets the 1st and 2nd scope levels as a share of your FOV. 100%% is no zoom. Mouse sensitivity follows the game's zoom.");
			UI::Options("Override zoom", [&]
			{
				UI::SliderFloat("1st zoom", &F.ZoomScale1, 0.05f, 1.f, "%.2fx FOV");
				UI::SliderFloat("2nd zoom", &F.ZoomScale2, 0.05f, 1.f, "%.2fx FOV");
			});
		}

		if (SelectedTab == 4)
		{
			GetSkinChanger()->DrawMenu();
		}

		if (SelectedTab == 5)
		{
			auto& T = GetConfig()->Thirdperson;
			UI::Toggle("Thirdperson", &T.Enabled, &T.Bind);
			UI::Options("Thirdperson", [&]
			{
				UI::SliderFloat("Distance", &T.Distance, 50.f, 300.f, "%.0f");
			});

			auto& S = GetConfig()->Misc;
			UI::Toggle("Health shot effect on kill", &S.KillHealthShotEffect);
			UI::Toggle("Hit Marker", &S.Sounds);
			UI::Options("Hit Marker", [&]
			{
				UI::Toggle("World hitmarker", &S.WorldHitMarker);
				ImGui::SetItemTooltip("Shows a marker at the player you hit.");
				UI::Toggle("Screen hitmarker", &S.ScreenHitMarker);
				ImGui::SetItemTooltip("Shows a marker at the center of the screen.");
				ImGui::Separator();

				static constexpr auto Names = []
				{
					std::array<const char*, std::size(MiscSoundChoices)> Labels{};
					for (std::size_t Index = 0; Index < Labels.size(); ++Index)
						Labels[Index] = MiscSoundChoices[Index].Label;
					return Labels;
				}();

				const bool HitEnabled = UI::Toggle("Play hit sound", &S.HitSound) && S.HitSound;
				if (UI::Combo("Hit sound", &S.HitSoundChoice, Names.data(), static_cast<int>(Names.size())) || HitEnabled)
					Misc::PlaySoundChoice(S.HitSoundChoice);

				const bool KillEnabled = UI::Toggle("Play kill sound", &S.KillSound) && S.KillSound;
				ImGui::SetItemTooltip("Plays the kill sound on a lethal hit, in place of the hit sound.");
				if (UI::Combo("Kill sound", &S.KillSoundChoice, Names.data(), static_cast<int>(Names.size())) || KillEnabled)
					Misc::PlaySoundChoice(S.KillSoundChoice);
			});
			UI::Toggle("Auto defuse", &S.AutoDefuse, &S.AutoDefuseBind);
			ImGui::SetItemTooltip("CT: holds use on the planted bomb once you are in reach (62 units), aiming at it in the command only.");
			UI::Options("Auto defuse", [&]
			{
				UI::Toggle("Only if in time", &S.DefuseOnlyInTime);
				ImGui::SetItemTooltip("Only starts when the defuse (5 s with a kit, 10 s without) can finish before the bomb goes off.");
			});

			UI::Toggle("Bullet tracers", &S.BulletTracers, &S.BulletTracersBind);
			UI::Options("Bullet tracers", [&]
			{
				ImGui::ColorEdit4("Color", S.TracerColor, ColorFlags);
				UI::Toggle("Hits only", &S.TracerHitsOnly);
				ImGui::SetItemTooltip("Shows a tracer for shots that damage a player.");
			});

			UI::Toggle("Auto buy", &S.AutoBuy);
			ImGui::SetItemTooltip("Buys weapons before armor and utility. Waits for buying to become available each round.");
			UI::Options("Auto buy", [&]
			{
				static const char* Primaries[] = { "None", "AWP", "SSG 08", "Auto sniper", "AK-47 / M4A4", "SG 553 / AUG" };
				UI::Combo("Primary", &S.BuyPrimary, Primaries, IM_ARRAYSIZE(Primaries));
				static const char* Secondaries[] = { "None", "Desert Eagle", "Dual Berettas", "P250", "Tec-9 / Five-SeveN" };
				UI::Combo("Secondary", &S.BuySecondary, Secondaries, IM_ARRAYSIZE(Secondaries));
				UI::MultiCombo("Utility", {
					{ "Armor", &S.BuyArmor }, { "Defuser", &S.BuyDefuser }, { "Zeus", &S.BuyTaser },
					{ "HE grenade", &S.BuyHE }, { "Molotov", &S.BuyMolotov }, { "Smoke", &S.BuySmoke }, { "Flash", &S.BuyFlash },
				});
			});
		}

		if (SelectedTab == 6)
		{
			auto& S = GetConfig()->NadePred;
			UI::Toggle("Nade prediction", &S.Enabled, &S.Bind);
			UI::Toggle("Keep path after throw", &S.KeepAfterThrow);
			UI::Options("Keep path after throw", [&]
			{
				UI::SliderFloat("Erase delay", &S.TrailDelay, 0.f, 2.f, "%.2f s");
			});
			UI::Toggle("Only with pin pulled", &S.OnlyPinPulled);
			ImGui::SetItemTooltip("Draw the path only once you pull the pin. Off: whenever you hold a nade.");
			UI::Toggle("Enemy nades", &S.EnemyNades);
			ImGui::SetItemTooltip("Draws where enemies' nades in the air will go and go off.");
			UI::Options("Enemy nades", [&]
			{
				ImGui::ColorEdit4("Color", S.EnemyColor, ColorFlags);
			});
			UI::Toggle("Show bounces", &S.ShowBounces);

			UI::Section("Path colors");
			ImGui::ColorEdit4("Path", S.PathColor, ColorFlags);
			ImGui::ColorEdit4("Bounce", S.BounceColor, ColorFlags);
			ImGui::ColorEdit4("Detonation", S.DetonateColor, ColorFlags);

			UI::Section("Throwing");
			UI::Toggle("Straight throw", &S.StraightThrow, &S.StraightThrowBind);
			ImGui::SetItemTooltip("Cancels the sideways drift from strafing, so the nade flies where you aim.");
			auto& A = S.AutoRelease;
			UI::Toggle("Auto release", &A.Enabled, &A.Bind);
			ImGui::SetItemTooltip("While you hold a nade, lets go as soon as one of the checked results is predicted.");
			UI::Options("Auto release", [&]
			{
				UI::Toggle("Only with pin pulled", &A.OnlyPinPulled);
				ImGui::SetItemTooltip("On: only lets go of a nade you are holding back.\nOff: just have the nade out; it pulls the pin and throws by itself when the result is good.");
				UI::Toggle("HE damage", &A.Damage);
				UI::Options("HE damage", [&]
				{
					UI::SliderInt("Min damage", &A.MinDamage, 1, 100);
					UI::Toggle("Or lethal", &A.Lethal);
				});
				UI::Toggle("Flash enemy", &A.Flash);
				UI::Options("Flash enemy", [&]
				{
					UI::SliderFloat("Min blind time", &A.MinFlashTime, 0.5f, 5.f, "%.1f s");
				});
				UI::Toggle("Smoke puts out molotov", &A.Extinguish);

				UI::Toggle("Molotov near enemy", &A.Distance);
				ImGui::SetItemTooltip("Molotov / incendiary: lets go once it is predicted to burn this close to an enemy.");
				UI::Options("Molotov near enemy", [&]
				{
					UI::SliderFloat("Max distance", &A.MaxDistance, 16.f, 500.f, "%.0f u");
				});
			});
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
			ImGui::TextUnformatted("Click the gear beside a feature to open its settings.");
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
