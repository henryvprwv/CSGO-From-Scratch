#pragma once

#include <ImGui/imgui.h>

#include <Core/Config/Keybinds.h>

#include <Windows.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>

// "Liquid glass" look: translucent dark panels with a bright rim that is strongest at the top left
// and bottom right (light catching the edge), a faint inner rim, soft sheen and shadow, and one blue
// accent. Everything here is plain ImGui drawing, there is no blur behind the panels.
namespace UI
{
	inline const ImVec4 Accent = ImVec4(0.04f, 0.52f, 1.f, 1.f);
	inline const ImVec4 Muted = ImVec4(1.f, 1.f, 1.f, 0.50f);

	constexpr float Pi = 3.14159265f;

	// ---- glass primitives --------------------------------------------------------------------

	// A thin outline of a rounded rectangle whose brightness changes around it: light from the top
	// left, a weaker bounce at the bottom right and almost nothing on the other two corners.
	inline void Rim(ImDrawList* Draw, ImVec2 Min, ImVec2 Max, float Radius, float Strength = 1.f,
		float Inset = 0.f, ImVec4 Tint = ImVec4(1.f, 1.f, 1.f, 1.f), float Thickness = 1.f)
	{
		Min.x += Inset; Min.y += Inset;
		Max.x -= Inset; Max.y -= Inset;
		Radius = (std::max)(Radius - Inset, 1.f);
		Radius = (std::min)(Radius, (std::min)(Max.x - Min.x, Max.y - Min.y) * 0.5f);

		constexpr int Seg = 8;
		constexpr int Count = 4 * (Seg + 1);
		ImVec2 Points[Count];

		const ImVec2 Centre[4] = { { Min.x + Radius, Min.y + Radius }, { Max.x - Radius, Min.y + Radius },
			{ Max.x - Radius, Max.y - Radius }, { Min.x + Radius, Max.y - Radius } };
		const float Start[4] = { Pi, 1.5f * Pi, 0.f, 0.5f * Pi };

		int N = 0;
		for (int C = 0; C < 4; ++C)
			for (int S = 0; S <= Seg; ++S)
			{
				const float A = Start[C] + (Pi * 0.5f) * S / Seg;
				Points[N++] = ImVec2(Centre[C].x + std::cos(A) * Radius, Centre[C].y + std::sin(A) * Radius);
			}

		const float W = (std::max)(Max.x - Min.x, 1.f), H = (std::max)(Max.y - Min.y, 1.f);
		for (int I = 0; I < Count; ++I)
		{
			const ImVec2 P = Points[I], Q = Points[(I + 1) % Count];
			const float MX = (P.x + Q.x) * 0.5f, MY = (P.y + Q.y) * 0.5f;
			const float T = ((MX - Min.x) / W + (MY - Min.y) / H) * 0.5f;   // 0 top left .. 1 bottom right

			const float Light = 0.06f + 0.62f * std::pow(1.f - T, 4.f) + 0.30f * std::pow(T, 5.f);
			const float Alpha = (std::min)(Light * Strength, 1.f);
			Draw->AddLine(P, Q, ImGui::GetColorU32(ImVec4(Tint.x, Tint.y, Tint.z, Alpha)), Thickness);
		}
	}

	// Translucent fill with a soft highlight along the top.
	inline void GlassFill(ImDrawList* Draw, ImVec2 Min, ImVec2 Max, float Radius, ImVec4 Colour, float Sheen = 0.f)
	{
		Draw->AddRectFilled(Min, Max, ImGui::GetColorU32(Colour), Radius);
		if (Sheen > 0.f)
		{
			const float Height = (std::min)(Max.y - Min.y - Radius, 110.f);
			if (Height > 4.f)
				Draw->AddRectFilledMultiColor(ImVec2(Min.x + Radius, Min.y + 1.5f), ImVec2(Max.x - Radius, Min.y + 1.5f + Height),
					ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, Sheen)), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, Sheen * 0.7f)),
					ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.f)), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.f)));
		}
	}

	// Rim plus a dimmer inner rim: the edge looks like it has thickness.
	inline void GlassEdge(ImDrawList* Draw, ImVec2 Min, ImVec2 Max, float Radius, float Strength = 1.f, ImVec4 Tint = ImVec4(1.f, 1.f, 1.f, 1.f))
	{
		Rim(Draw, Min, Max, Radius, Strength, 0.f, Tint);
		Rim(Draw, Min, Max, Radius, Strength * 0.30f, 2.5f, Tint);
	}

	// Soft shadow around a panel, drawn behind everything.
	inline void Shadow(ImVec2 Min, ImVec2 Max, float Radius)
	{
		ImDrawList* Draw = ImGui::GetBackgroundDrawList();
		for (int I = 0; I < 12; ++I)
		{
			const float E = 2.f + I * 3.f;
			const float Alpha = 0.075f * std::pow(1.f - I / 12.f, 2.f);
			Draw->AddRect(ImVec2(Min.x - E, Min.y - E + 8.f), ImVec2(Max.x + E, Max.y + E + 8.f),
				ImGui::GetColorU32(ImVec4(0.f, 0.f, 0.f, Alpha)), Radius + E, 0, 3.5f);
		}
	}

	// ---- setup -------------------------------------------------------------------------------

	inline void Setup()
	{
		ImGuiIO& IO = ImGui::GetIO();

		// Segoe UI is on every Windows install and close to the fonts this style is usually drawn in
		char Path[MAX_PATH] = {};
		const UINT Length = GetWindowsDirectoryA(Path, MAX_PATH);
		ImFont* Font = nullptr;
		if (Length > 0 && Length < MAX_PATH - 20)
		{
			strcat_s(Path, "\\Fonts\\segoeui.ttf");
			if (GetFileAttributesA(Path) != INVALID_FILE_ATTRIBUTES)
				Font = IO.Fonts->AddFontFromFileTTF(Path, 17.f);
		}
		if (!Font) IO.Fonts->AddFontDefault();

		ImGuiStyle& S = ImGui::GetStyle();
		S.WindowPadding = ImVec2(12.f, 12.f);
		S.FramePadding = ImVec2(11.f, 6.f);
		S.ItemSpacing = ImVec2(10.f, 9.f);
		S.ItemInnerSpacing = ImVec2(8.f, 6.f);
		S.ScrollbarSize = 7.f;
		S.GrabMinSize = 14.f;
		S.WindowBorderSize = 0.f;
		S.ChildBorderSize = 0.f;
		S.PopupBorderSize = 1.f;
		S.FrameBorderSize = 1.f;   // glass edge on every input
		S.WindowRounding = 20.f;
		S.ChildRounding = 16.f;
		S.FrameRounding = 11.f;
		S.PopupRounding = 14.f;
		S.ScrollbarRounding = 9.f;
		S.GrabRounding = 10.f;
		S.SeparatorTextBorderSize = 1.f;
		S.SeparatorTextAlign = ImVec2(0.f, 0.5f);
		S.SeparatorTextPadding = ImVec2(0.f, 4.f);

		ImVec4* C = S.Colors;
		const ImVec4 Clear(0.f, 0.f, 0.f, 0.f);
		auto White = [](float A) { return ImVec4(1.f, 1.f, 1.f, A); };
		auto Blue = [](float A) { return ImVec4(0.04f, 0.52f, 1.f, A); };

		C[ImGuiCol_Text] = ImVec4(1.f, 1.f, 1.f, 0.92f);
		C[ImGuiCol_TextDisabled] = ImVec4(1.f, 1.f, 1.f, 0.32f);
		C[ImGuiCol_WindowBg] = Clear;   // drawn by hand
		C[ImGuiCol_ChildBg] = Clear;
		C[ImGuiCol_PopupBg] = ImVec4(0.06f, 0.07f, 0.11f, 0.98f);
		C[ImGuiCol_Border] = White(0.16f);
		C[ImGuiCol_BorderShadow] = Clear;
		C[ImGuiCol_FrameBg] = White(0.07f);
		C[ImGuiCol_FrameBgHovered] = White(0.11f);
		C[ImGuiCol_FrameBgActive] = White(0.15f);
		C[ImGuiCol_TitleBg] = Clear;
		C[ImGuiCol_TitleBgActive] = Clear;
		C[ImGuiCol_TitleBgCollapsed] = Clear;
		C[ImGuiCol_MenuBarBg] = Clear;
		C[ImGuiCol_ScrollbarBg] = Clear;
		C[ImGuiCol_ScrollbarGrab] = White(0.20f);
		C[ImGuiCol_ScrollbarGrabHovered] = White(0.32f);
		C[ImGuiCol_ScrollbarGrabActive] = Blue(0.85f);
		C[ImGuiCol_CheckMark] = Accent;
		C[ImGuiCol_SliderGrab] = ImVec4(1.f, 1.f, 1.f, 0.88f);
		C[ImGuiCol_SliderGrabActive] = ImVec4(1.f, 1.f, 1.f, 1.f);
		C[ImGuiCol_Button] = White(0.09f);
		C[ImGuiCol_ButtonHovered] = White(0.15f);
		C[ImGuiCol_ButtonActive] = Blue(0.75f);
		C[ImGuiCol_Header] = Blue(0.28f);
		C[ImGuiCol_HeaderHovered] = Blue(0.42f);
		C[ImGuiCol_HeaderActive] = Blue(0.58f);
		C[ImGuiCol_Separator] = White(0.09f);
		C[ImGuiCol_SeparatorHovered] = Blue(0.6f);
		C[ImGuiCol_SeparatorActive] = Accent;
		C[ImGuiCol_ResizeGrip] = White(0.06f);
		C[ImGuiCol_ResizeGripHovered] = Blue(0.6f);
		C[ImGuiCol_ResizeGripActive] = Accent;
		C[ImGuiCol_Tab] = Clear;
		C[ImGuiCol_TabHovered] = Blue(0.45f);
		C[ImGuiCol_TextSelectedBg] = Blue(0.35f);
		C[ImGuiCol_NavCursor] = Clear;
		C[ImGuiCol_ModalWindowDimBg] = ImVec4(0.f, 0.f, 0.f, 0.55f);
	}

	// The big panel behind everything: call right after Begin.
	inline void WindowBackground()
	{
		const ImVec2 Pos = ImGui::GetWindowPos();
		const ImVec2 Size = ImGui::GetWindowSize();
		const ImVec2 Max(Pos.x + Size.x, Pos.y + Size.y);
		const float R = ImGui::GetStyle().WindowRounding;

		Shadow(Pos, Max, R);

		ImDrawList* Draw = ImGui::GetWindowDrawList();
		GlassFill(Draw, Pos, Max, R, ImVec4(0.040f, 0.048f, 0.075f, 0.95f), 0.06f);

		// a cool glow in one corner, like a reflection
		Draw->AddRectFilledMultiColor(ImVec2(Max.x - 330.f, Max.y - 220.f), ImVec2(Max.x - R, Max.y - R),
			ImGui::GetColorU32(ImVec4(0.04f, 0.52f, 1.f, 0.f)), ImGui::GetColorU32(ImVec4(0.04f, 0.52f, 1.f, 0.f)),
			ImGui::GetColorU32(ImVec4(0.04f, 0.52f, 1.f, 0.10f)), ImGui::GetColorU32(ImVec4(0.04f, 0.52f, 1.f, 0.f)));

		GlassEdge(Draw, Pos, Max, R, 1.15f);
	}

	// A panel inside the window (the page area): call with the rectangle it will occupy.
	inline void PanelBackground(ImDrawList* Draw, ImVec2 Min, ImVec2 Max, float Radius)
	{
		GlassFill(Draw, Min, Max, Radius, ImVec4(1.f, 1.f, 1.f, 0.035f), 0.03f);
		GlassEdge(Draw, Min, Max, Radius, 0.75f);
	}

	// ---- widgets -----------------------------------------------------------------------------

	// A switch instead of a check box. The label is on the right of the switch, so
	// ImGui::SameLine(x) after it still works.
	inline bool ToggleSwitch(const char* Label, bool* Value)
	{
		const float Height = 22.f;
		const float Width = 40.f;
		const char* LabelEnd = std::strstr(Label, "##");
		const char* TextEnd = LabelEnd ? LabelEnd : Label + std::strlen(Label);
		const float TextWidth = ImGui::CalcTextSize(Label, TextEnd).x;
		const float TextHeight = ImGui::GetTextLineHeight();

		const ImVec2 Pos = ImGui::GetCursorScreenPos();
		const float RowHeight = (std::max)(Height, TextHeight) + 4.f;
		const float Gap = TextWidth > 0.f ? 10.f : 0.f;

		ImGui::PushID(Label);
		const bool Pressed = ImGui::InvisibleButton("##toggle", ImVec2(Width + Gap + TextWidth, RowHeight));
		ImGui::PopID();
		if (Pressed) *Value = !*Value;

		const ImGuiID Id = ImGui::GetItemID();
		float& Anim = *ImGui::GetStateStorage()->GetFloatRef(Id, *Value ? 1.f : 0.f);
		const float Target = *Value ? 1.f : 0.f;
		Anim += (Target - Anim) * (std::min)(1.f, ImGui::GetIO().DeltaTime * 14.f);
		if (std::abs(Target - Anim) < 0.002f) Anim = Target;

		const bool Hovered = ImGui::IsItemHovered();
		ImDrawList* Draw = ImGui::GetWindowDrawList();
		const float Top = Pos.y + (RowHeight - Height) * 0.5f;
		const ImVec2 Min(Pos.x, Top);
		const ImVec2 Max(Pos.x + Width, Top + Height);

		const ImVec4 Off = ImVec4(1.f, 1.f, 1.f, Hovered ? 0.16f : 0.11f);
		const ImVec4 On = ImVec4(Accent.x, Accent.y, Accent.z, 0.92f);
		const ImVec4 Track(Off.x + (On.x - Off.x) * Anim, Off.y + (On.y - Off.y) * Anim,
			Off.z + (On.z - Off.z) * Anim, Off.w + (On.w - Off.w) * Anim);

		Draw->AddRectFilled(Min, Max, ImGui::GetColorU32(Track), Height * 0.5f);
		Rim(Draw, Min, Max, Height * 0.5f, 0.9f);

		// the knob is a little glass bead
		const float Radius = Height * 0.5f - 3.f;
		const ImVec2 Knob(Min.x + Height * 0.5f + (Width - Height) * Anim, Top + Height * 0.5f);
		Draw->AddCircleFilled(Knob, Radius, ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.92f)), 24);
		Draw->AddCircle(Knob, Radius, ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.55f)), 24, 1.f);

		if (TextWidth > 0.f)
			Draw->AddText(ImVec2(Pos.x + Width + Gap, Pos.y + (RowHeight - TextHeight) * 0.5f),
				ImGui::GetColorU32(ImGuiCol_Text), Label, TextEnd);

		return Pressed;
	}

	// right-click: a key bind for this option
	inline bool Toggle(const char* Label, bool* Value)
	{
		const bool Pressed = ToggleSwitch(Label, Value);
		Keybinds::Attach(Value);
		return Pressed;
	}

	// a feature's switch: right-click edits the feature's own key and mode
	inline bool Toggle(const char* Label, bool* Value, KeyBind* Bind)
	{
		const bool Pressed = ToggleSwitch(Label, Value);
		const char* End = std::strstr(Label, "##");
		const std::string Name(Label, End ? End : Label + std::strlen(Label));
		Keybinds::AttachFeature(Bind, Name.c_str());
		return Pressed;
	}

	inline constexpr float GearSize = 26.f;

	template <typename DrawOptions>
	void Options(const char* Label, const DrawOptions& Draw)
	{
		ImGui::SameLine();
		const float Space = ImGui::GetContentRegionAvail().x - GearSize;
		if (Space > 0.f) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Space);

		ImGui::PushID(Label);
		if (ImGui::InvisibleButton("##Gear", ImVec2(GearSize, GearSize), ImGuiButtonFlags_EnableNav))
			ImGui::OpenPopup("##Options");
		const bool Open = ImGui::IsPopupOpen("##Options");
		const bool Hovered = ImGui::IsItemHovered();
		const ImVec2 Min = ImGui::GetItemRectMin();
		const ImVec2 Max = ImGui::GetItemRectMax();
		const ImVec2 Center((Min.x + Max.x) * 0.5f, (Min.y + Max.y) * 0.5f);
		ImDrawList* List = ImGui::GetWindowDrawList();
		List->AddRectFilled(Min, Max, ImGui::GetColorU32(Open ? ImGuiCol_ButtonActive :
			Hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button), 7.f);
		const ImU32 Ink = ImGui::GetColorU32(ImGuiCol_Text);
		List->AddCircle(Center, 5.f, Ink, 20, 1.5f);
		List->AddCircleFilled(Center, 1.5f, Ink, 12);
		for (int Tooth = 0; Tooth < 8; ++Tooth)
		{
			const float Angle = Tooth * (Pi / 4.f);
			const float X = std::cos(Angle), Y = std::sin(Angle);
			List->AddLine(ImVec2(Center.x + X * 5.f, Center.y + Y * 5.f),
				ImVec2(Center.x + X * 7.5f, Center.y + Y * 7.5f), Ink, 2.f);
		}
		ImGui::SetItemTooltip("%s settings", Label);

		if (Open)
		{
			const ImVec2 Screen = ImGui::GetIO().DisplaySize;
			const float Width = std::clamp(Screen.x - 24.f, 220.f, 440.f);
			const float Height = std::clamp(Screen.y - 24.f, 140.f, 520.f);
			ImGui::SetNextWindowSizeConstraints(ImVec2(Width, 0.f), ImVec2(Width, Height));
			if (ImGui::BeginPopup("##Options"))
			{
				ImGui::SeparatorText(Label);
				ImGui::PushItemWidth(Width * 0.54f);
				Draw();
				ImGui::PopItemWidth();
				ImGui::EndPopup();
			}
		}
		ImGui::PopID();
	}

	struct ComboChoice { const char* Label; bool* Value; };

	inline void MultiCombo(const char* Label, std::initializer_list<ComboChoice> Choices)
	{
		std::string Preview;
		for (const auto& Choice : Choices)
		{
			if (!*Choice.Value) continue;
			if (!Preview.empty()) Preview += ", ";
			Preview += Choice.Label;
		}
		if (ImGui::BeginCombo(Label, Preview.empty() ? "None" : Preview.c_str()))
		{
			for (const auto& Choice : Choices)
				Toggle(Choice.Label, Choice.Value);
			ImGui::EndCombo();
		}
	}

	// ImGui's combo and sliders, plus a key bind on right-click (see Keybinds.h)
	inline bool Combo(const char* Label, int* Value, const char* const Items[], int Count)
	{
		const bool Changed = ImGui::Combo(Label, Value, Items, Count);
		Keybinds::Attach(Value, Items, Count);
		return Changed;
	}

	inline bool SliderInt(const char* Label, int* Value, int Min, int Max, const char* Format = "%d")
	{
		const bool Changed = ImGui::SliderInt(Label, Value, Min, Max, Format);
		Keybinds::Attach(Value, nullptr, 0, static_cast<float>(Min), static_cast<float>(Max));
		return Changed;
	}

	inline bool SliderFloat(const char* Label, float* Value, float Min, float Max, const char* Format = "%.3f")
	{
		const bool Changed = ImGui::SliderFloat(Label, Value, Min, Max, Format);
		Keybinds::Attach(Value, nullptr, 0, Min, Max);
		return Changed;
	}

	// Group heading: small blue text with a thin line.
	inline void Section(const char* Label)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.72f, 1.f, 1.f));
		ImGui::SeparatorText(Label);
		ImGui::PopStyleColor();
	}

	// Sidebar entry. Returns true when clicked.
	inline bool SidebarTab(const char* Label, bool Selected)
	{
		const float Width = ImGui::GetContentRegionAvail().x;
		const ImVec2 Size(Width, 36.f);
		const ImVec2 Pos = ImGui::GetCursorScreenPos();

		ImGui::PushID(Label);
		const bool Clicked = ImGui::InvisibleButton("##tab", Size);
		ImGui::PopID();

		const bool Hovered = ImGui::IsItemHovered();
		ImDrawList* Draw = ImGui::GetWindowDrawList();
		const ImVec2 Max(Pos.x + Size.x, Pos.y + Size.y);

		if (Selected)
		{
			// a glass pill with the accent in its edge
			GlassFill(Draw, Pos, Max, 12.f, ImVec4(Accent.x, Accent.y, Accent.z, 0.20f), 0.06f);
			GlassEdge(Draw, Pos, Max, 12.f, 1.1f, ImVec4(0.55f, 0.78f, 1.f, 1.f));
		}
		else if (Hovered)
		{
			GlassFill(Draw, Pos, Max, 12.f, ImVec4(1.f, 1.f, 1.f, 0.05f));
			Rim(Draw, Pos, Max, 12.f, 0.55f);
		}

		const float TextHeight = ImGui::GetTextLineHeight();
		const ImVec4 Colour = Selected ? ImVec4(1.f, 1.f, 1.f, 1.f) : ImVec4(1.f, 1.f, 1.f, Hovered ? 0.85f : 0.58f);
		Draw->AddText(ImVec2(Pos.x + 18.f, Pos.y + (Size.y - TextHeight) * 0.5f), ImGui::GetColorU32(Colour), Label);

		return Clicked;
	}

	inline void SidebarHeading(const char* Label)
	{
		ImGui::Dummy(ImVec2(0.f, 2.f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 1.f, 1.f, 0.30f));
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10.f);
		ImGui::TextUnformatted(Label);
		ImGui::PopStyleColor();
	}

	// Rounded badge with a letter, used as the logo.
	inline void Logo(const char* Letter, const char* Title, const char* Subtitle)
	{
		const ImVec2 Pos = ImGui::GetCursorScreenPos();
		ImDrawList* Draw = ImGui::GetWindowDrawList();
		const float Size = 40.f;
		const ImVec2 Max(Pos.x + Size, Pos.y + Size);

		GlassFill(Draw, Pos, Max, 13.f, ImVec4(Accent.x, Accent.y, Accent.z, 0.30f), 0.12f);
		GlassEdge(Draw, Pos, Max, 13.f, 1.2f, ImVec4(0.6f, 0.8f, 1.f, 1.f));
		const ImVec2 LetterSize = ImGui::CalcTextSize(Letter);
		Draw->AddText(ImVec2(Pos.x + (Size - LetterSize.x) * 0.5f, Pos.y + (Size - LetterSize.y) * 0.5f),
			ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 1.f)), Letter);

		Draw->AddText(ImVec2(Max.x + 10.f, Pos.y + 3.f), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.96f)), Title);
		Draw->AddText(ImVec2(Max.x + 10.f, Pos.y + 22.f), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.40f)), Subtitle);

		ImGui::Dummy(ImVec2(Size, Size + 4.f));
	}

	// Rounded button in a row (category picker). Returns true when clicked.
	inline bool Pill(const char* Label, bool Selected)
	{
		const ImVec2 Text = ImGui::CalcTextSize(Label);
		const ImVec2 Size(Text.x + 32.f, 32.f);
		const ImVec2 Pos = ImGui::GetCursorScreenPos();

		ImGui::PushID(Label);
		const bool Clicked = ImGui::InvisibleButton("##pill", Size);
		ImGui::PopID();

		const bool Hovered = ImGui::IsItemHovered();
		ImDrawList* Draw = ImGui::GetWindowDrawList();
		const ImVec2 Max(Pos.x + Size.x, Pos.y + Size.y);
		const float R = Size.y * 0.5f;

		if (Selected)
		{
			GlassFill(Draw, Pos, Max, R, ImVec4(Accent.x, Accent.y, Accent.z, 0.28f), 0.08f);
			GlassEdge(Draw, Pos, Max, R, 1.15f, ImVec4(0.55f, 0.78f, 1.f, 1.f));
		}
		else
		{
			GlassFill(Draw, Pos, Max, R, ImVec4(1.f, 1.f, 1.f, Hovered ? 0.09f : 0.05f));
			Rim(Draw, Pos, Max, R, Hovered ? 0.9f : 0.6f);
		}

		Draw->AddText(ImVec2(Pos.x + 16.f, Pos.y + (Size.y - Text.y) * 0.5f),
			ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, Selected ? 1.f : (Hovered ? 0.85f : 0.62f))), Label);
		return Clicked;
	}

	// A picture on a glass card with a name under it, used for weapons / skins / agents.
	// Tex is an ImTextureID (0 while the picture is still loading). Rarity is a colour for the strip, 0 = none.
	inline bool Card(const char* Id, ImVec2 Size, bool Selected, std::uint64_t Tex, const char* Title, std::uint32_t Rarity = 0, bool Marked = false, bool NoImage = false)
	{
		const ImVec2 Pos = ImGui::GetCursorScreenPos();
		ImGui::PushID(Id);
		const bool Clicked = ImGui::InvisibleButton("##card", Size);
		ImGui::PopID();

		const ImGuiID Key = ImGui::GetItemID();
		float& Hover = *ImGui::GetStateStorage()->GetFloatRef(Key, 0.f);
		const bool Hovered = ImGui::IsItemHovered();
		Hover += ((Hovered ? 1.f : 0.f) - Hover) * (std::min)(1.f, ImGui::GetIO().DeltaTime * 16.f);

		ImDrawList* Draw = ImGui::GetWindowDrawList();
		const ImVec2 Max(Pos.x + Size.x, Pos.y + Size.y);
		const float R = 14.f;

		if (!ImGui::IsRectVisible(Pos, Max)) return Clicked;

		const float Fill = 0.04f + 0.05f * Hover + (Selected ? 0.05f : 0.f);
		GlassFill(Draw, Pos, Max, R, ImVec4(1.f, 1.f, 1.f, Fill), 0.04f);
		if (Selected)
			Draw->AddRectFilled(Pos, Max, ImGui::GetColorU32(ImVec4(Accent.x, Accent.y, Accent.z, 0.16f)), R);
		GlassEdge(Draw, Pos, Max, R, Selected ? 1.5f : 0.6f + 0.5f * Hover,
			Selected ? ImVec4(0.45f, 0.72f, 1.f, 1.f) : ImVec4(1.f, 1.f, 1.f, 1.f));

		// picture, 4:3, centred in the upper part of the card
		const float PadX = 8.f, TopPad = 6.f, TextArea = 28.f;
		const float BoxW = Size.x - PadX * 2.f, BoxH = Size.y - TopPad - TextArea;
		float W = BoxW, H = W * 0.75f;
		if (H > BoxH) { H = BoxH; W = H / 0.75f; }
		const ImVec2 ImgMin(Pos.x + (Size.x - W) * 0.5f, Pos.y + TopPad + (BoxH - H) * 0.5f);
		const ImVec2 ImgMax(ImgMin.x + W, ImgMin.y + H);

		if (NoImage)
		{
			// "off": a ring with a slash
			const ImVec2 Mid((ImgMin.x + ImgMax.x) * 0.5f, (ImgMin.y + ImgMax.y) * 0.5f);
			const ImU32 Line = ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.35f));
			Draw->AddCircle(Mid, 20.f, Line, 32, 2.f);
			Draw->AddLine(ImVec2(Mid.x - 14.f, Mid.y + 14.f), ImVec2(Mid.x + 14.f, Mid.y - 14.f), Line, 2.f);
		}
		else if (Tex)
			Draw->AddImage(static_cast<ImTextureID>(Tex), ImgMin, ImgMax);
		else
		{
			const float Pulse = 0.04f + 0.03f * (0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 3.f));
			Draw->AddRectFilled(ImVec2(ImgMin.x + 6.f, ImgMin.y + 6.f), ImVec2(ImgMax.x - 6.f, ImgMax.y - 6.f),
				ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, Pulse)), 10.f);
		}

		if (Rarity)
		{
			const ImVec4 C = ImGui::ColorConvertU32ToFloat4(Rarity);
			Draw->AddRectFilled(ImVec2(Pos.x + 18.f, Max.y - TextArea - 3.f), ImVec2(Max.x - 18.f, Max.y - TextArea - 1.f),
				ImGui::GetColorU32(ImVec4(C.x, C.y, C.z, 0.95f)), 1.f);
		}

		if (Marked)
			Draw->AddCircleFilled(ImVec2(Max.x - 14.f, Pos.y + 14.f), 4.5f, ImGui::GetColorU32(Accent), 16);

		// name, centred, cut off at the card edge
		const ImVec2 TextSize = ImGui::CalcTextSize(Title);
		const float AvailW = Size.x - 14.f;
		const float TextX = TextSize.x < AvailW ? Pos.x + (Size.x - TextSize.x) * 0.5f : Pos.x + 7.f;
		Draw->PushClipRect(ImVec2(Pos.x + 6.f, Max.y - TextArea), ImVec2(Max.x - 6.f, Max.y - 2.f), true);
		Draw->AddText(ImVec2(TextX, Max.y - TextArea + (TextArea - TextSize.y) * 0.5f - 1.f),
			ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, Selected ? 1.f : 0.80f)), Title);
		Draw->PopClipRect();

		if (Hovered) ImGui::SetTooltip("%s", Title);
		return Clicked;
	}

	// Lays cards out in rows: call after each card. WindowX2 is the right edge to wrap at.
	inline void GridNext(bool HasNext, float CardWidth, float WindowX2)
	{
		const float LastX2 = ImGui::GetItemRectMax().x;
		const float NextX2 = LastX2 + ImGui::GetStyle().ItemSpacing.x + CardWidth;
		if (HasNext && NextX2 <= WindowX2) ImGui::SameLine();
	}
}
