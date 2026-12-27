#include "Visuals.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <unordered_map>

#include <d3d9.h>
#include <ImGui/imgui.h>

#include <Volvo/Classes/CEntity.h>
#include <Volvo/Classes/CClientClass.h>
#include <Core/Interfaces/Interfaces.h>
#include <Core/Config/Config.h>
#include <Core/Config/Keybinds.h>
#include <Core/Assets/GameAssets.h>

namespace
{
	const std::string IconDir = "materials/panorama/images/icons/equipment/";

	void SetColor(const float (&C)[4])
	{
		GetInterfaces()->Surface->DrawSetColor(static_cast<int>(C[0] * 255.f), static_cast<int>(C[1] * 255.f),
			static_cast<int>(C[2] * 255.f), static_cast<int>(C[3] * 255.f));
	}

	std::uint32_t Pack(const float (&C)[4], float AlphaScale = 1.f)
	{
		auto B = [](float V) { return static_cast<std::uint32_t>(std::clamp(V, 0.f, 1.f) * 255.f + 0.5f); };
		return IM_COL32(B(C[0]), B(C[1]), B(C[2]), B(C[3] * AlphaScale));
	}

	bool ToScreen(const Vector& World, Vector& Screen)
	{
		return !GetInterfaces()->DebugOverlay->ScreenPosition(World, Screen);   // true = off screen
	}

	bool IsWeaponClass(const CClientClass& Class)
	{
		for (const CRecvTable* Table = Class.Table; Table && Table->Count > 0;)
		{
			if (std::string_view(Table->Name) == "DT_BaseCombatWeapon") return true;
			const auto& Base = Table->Props[0];
			if (Base.Type != ESendPropType::DATATABLE || std::string_view(Base.Name) != "baseclass") break;
			Table = Base.Table;
		}
		return false;
	}

	std::string GearName(std::string_view Icon)
	{
		if (Icon == "defuser") return "Defuse kit";
		if (Icon == "ak47") return "AK-47";
		if (Icon == "m4a1") return "M4A4";
		if (Icon == "m4a1_silencer") return "M4A1-S";
		if (Icon == "usp_silencer") return "USP-S";
		if (Icon == "hkp2000") return "P2000";
		if (Icon == "elite") return "Dual Berettas";
		if (Icon == "smokegrenade") return "Smoke";
		if (Icon == "hegrenade") return "HE grenade";
		if (Icon == "incgrenade") return "Incendiary";

		std::string Name(Icon);
		for (char& C : Name)
			C = C == '_' ? ' ' : static_cast<char>(std::toupper(static_cast<unsigned char>(C)));
		return Name;
	}

	// CPlantedC4::DoExplosionDamage -> CCSGameRules::RadiusDamage (gaussian falloff, the world ignored)
	// -> CCSPlayer::OnTakeDamage armor (blast: ratio 0.5, bonus 0.5). Bomb damage 500 unless the map
	// says otherwise (info_map_parameters bombradius, not sent to clients).
	float BombDamage(CEntity* Local, CEntity* Bomb, bool& Lethal)
	{
		constexpr float Damage = 500.f, Radius = Damage * 3.5f;
		const Vector Src = Bomb->GetAbsOrigin() + Vector{ 0.f, 0.f, 1.f };
		const Vector Body = Local->GetAbsOrigin() + Vector{ 0.f, 0.f, 36.f - 9.f * Local->GetDuckAmount() };
		const Vector Delta = Body - Src;
		const float Dist = std::sqrt(Delta.LengthSqr());
		if (Dist > Radius) { Lethal = false; return 0.f; }

		const float Sigma = Radius / 3.f;
		float Health = Damage * std::exp(-Dist * Dist / (2.f * Sigma * Sigma));

		if (const int Armor = Local->GetArmor(); Armor > 0)
		{
			constexpr float Ratio = 0.5f, Bonus = 0.5f;
			const float ToHealth = Health * Ratio;
			const float ToArmor = (Health - ToHealth) * Bonus;
			Health = ToArmor > Armor ? Health - Armor / Bonus : ToHealth;
		}

		Lethal = static_cast<int>(Health) >= Local->GetHealth();
		return Health;
	}
}

Visuals* GetVisuals()
{
	static Visuals GVisuals{};
	return &GVisuals;
}

const char* Visuals::WeaponIcon(int Def)
{
	switch (Def)
	{
	case 1: return "deagle";        case 2: return "elite";         case 3: return "fiveseven";
	case 4: return "glock";         case 7: return "ak47";          case 8: return "aug";
	case 9: return "awp";           case 10: return "famas";        case 11: return "g3sg1";
	case 13: return "galilar";      case 14: return "m249";         case 16: return "m4a1";
	case 17: return "mac10";        case 19: return "p90";          case 20: return "zone_repulsor";
	case 23: return "mp5sd";        case 24: return "ump45";        case 25: return "xm1014";
	case 26: return "bizon";        case 27: return "mag7";         case 28: return "negev";
	case 29: return "sawedoff";     case 30: return "tec9";         case 31: return "taser";
	case 32: return "hkp2000";      case 33: return "mp7";          case 34: return "mp9";
	case 35: return "nova";         case 36: return "p250";         case 37: return "shield";
	case 38: return "scar20";       case 39: return "sg556";        case 40: return "ssg08";
	case 41: return "knifegg";      case 42: return "knife";        case 43: return "flashbang";
	case 44: return "hegrenade";    case 45: return "smokegrenade"; case 46: return "molotov";
	case 47: return "decoy";        case 48: return "incgrenade";   case 49: return "c4";
	case 57: return "healthshot";   case 59: return "knife_t";      case 60: return "m4a1_silencer";
	case 61: return "usp_silencer"; case 63: return "cz75a";        case 64: return "revolver";
	case 68: return "tagrenade";    case 69: return "fists";        case 70: return "breachcharge";
	case 72: return "tablet";       case 75: return "axe";          case 76: return "hammer";
	case 78: return "spanner";      case 80: return "knife";        case 81: return "firebomb";
	case 82: return "diversion";    case 83: return "frag_grenade"; case 84: return "snowball";
	case 85: return "bumpmine";
	case 500: return "bayonet";             case 503: return "knife_css";        case 505: return "knife_flip";
	case 506: return "knife_gut";           case 507: return "knife_karambit";   case 508: return "knife_m9_bayonet";
	case 509: return "knife_tactical";      case 512: return "knife_falchion";   case 514: return "knife_survival_bowie";
	case 515: return "knife_butterfly";     case 516: return "knife_push";       case 517: return "knife_cord";
	case 518: return "knife_canis";         case 519: return "knife_ursus";      case 520: return "knife_gypsy_jackknife";
	case 521: return "knife_outdoor";       case 522: return "knife_stiletto";   case 523: return "knife_widowmaker";
	case 525: return "knife_skeleton";
	default: return nullptr;
	}
}

void Visuals::OnPaintTraverse()
{
	Building = Frame{};

	if (GetInterfaces()->Engine->IsInGame())
	{
		if (auto* Local = CEntity::GetLocalPlayer())
		{
			ScanWorldItems(*Local);
			if (Keybinds::IsOn(GetConfig()->ESP)) ESP();
			if (Keybinds::IsOn(GetConfig()->ESP.Bomb)) BombESP();
		}
	}

	std::lock_guard Lock(ReadyLock);
	std::swap(Ready, Building);
}

void Visuals::ScanWorldItems(CEntity& Local)
{
	auto* I = GetInterfaces();
	auto* List = I->EntityList;
	Planted = Dropped = nullptr;
	CarrierIndex = 0;

	struct GearLabel { Vector Screen; float DistanceSquared; const char* Icon; };
	std::vector<GearLabel> Labels;
	const auto& Gear = GetConfig()->ESP.DroppedGear;
	const bool ShowGear = Keybinds::IsOn(Gear);
	const float Range = static_cast<float>(std::clamp(Gear.Range, 200, 2500));
	const Vector Origin = ShowGear ? Local.GetAbsOrigin() : Vector{};
	const int DefuserModel = ShowGear ? I->ModelInfo->GetModelIndex("models/weapons/w_defuser.mdl") : -1;
	int Width = 0, Height = 0;
	if (ShowGear) I->Engine->GetScreenSize(Width, Height);

	const int Highest = List->GetHighestEntityIndex();
	for (int Index = I->GlobalVars->MaxClients + 1; Index <= Highest; ++Index)
	{
		CEntity* E = List->GetClientEntity(Index);
		if (!E || E->IsDormant()) continue;

		const auto* Class = E->GetClientClass();
		if (!Class) continue;
		const int Id = Class->ClassID;
		if (Id == CClientClass::CPlantedC4)
		{
			if (E->C4Ticking() && !E->C4Defused()) Planted = E;
		}
		else if (Id == CClientClass::CC4)
		{
			if (CEntity* Owner = List->GetClientEntityFromHandle(E->OwnerEntity()))
				CarrierIndex = Owner->GetIndex();
			else
				Dropped = E;
		}
		else if (ShowGear)
		{
			constexpr int NoDraw = 1 << 5;   // EF_NODRAW in public/const.h
			constexpr unsigned long InvalidHandle = 0xfffffffful;
			const int Model = E->ModelIndex();
			if (Model <= 0 || (E->GetEffects() & NoDraw)) continue;

			const char* Icon = nullptr;
			if (Model == DefuserModel) Icon = "defuser";
			else if (IsWeaponClass(*Class) && E->WeaponOwner() == InvalidHandle)
				Icon = WeaponIcon(E->GetItemDefinitionIndex());
			if (!Icon) continue;

			const Vector Position = E->GetAbsOrigin();
			const float DistanceSquared = (Position - Origin).LengthSqr();
			if (!(DistanceSquared < Range * Range)) continue;
			Vector Screen;
			if (ToScreen(Position + Vector{ 0.f, 0.f, 4.f }, Screen) &&
				Screen.X >= 0.f && Screen.X < Width && Screen.Y >= 0.f && Screen.Y < Height)
				Labels.push_back({ Screen, DistanceSquared, Icon });
		}
	}

	constexpr int MaxLabels = 16;
	const int Limit = std::clamp(Gear.LabelLimit, 1, MaxLabels);
	std::ranges::sort(Labels, {}, &GearLabel::DistanceSquared);
	std::array<Vector, MaxLabels> Drawn;
	int Count = 0;
	for (const auto& Label : Labels)
	{
		const Vector& Screen = Label.Screen;
		if (std::any_of(Drawn.begin(), Drawn.begin() + Count, [&](const Vector& Other)
		{
			return std::abs(Screen.X - Other.X) < 70.f && std::abs(Screen.Y - Other.Y) < 28.f;
		})) continue;

		const float Fade = std::clamp((1.f - std::sqrt(Label.DistanceSquared) / Range) / 0.4f, 0.f, 1.f);
		const auto Colour = Pack(Gear.Color, Fade);
		if ((Colour >> IM_COL32_A_SHIFT) == 0) continue;
		Building.Icons.push_back({ IconDir + Label.Icon + ".svg", Screen.X, Screen.Y - 19.f, 15.f, Colour, true });
		Building.Texts.push_back({ GearName(Label.Icon), Screen.X, Screen.Y - 2.f, Colour, true });
		Drawn[Count++] = Screen;
		if (Count == Limit) break;
	}
}

void Visuals::ESP()
{
	const auto& Settings = GetConfig()->ESP;
	auto I = GetInterfaces();

	auto pLocal = CEntity::GetLocalPlayer();
	if (!pLocal) return;

	int W, H;
	I->Engine->GetScreenSize(W, H);

	for (int i = 1; i <= I->GlobalVars->MaxClients; i++)
	{
		auto Entity = I->EntityList->GetClientEntity(i);
		if (!Entity || !Entity->IsAlive() || Entity == pLocal) continue;
		if ((!Settings.Teammates && Entity->GetTeam() == pLocal->GetTeam()) || Entity->IsDormant()) continue;

		Vector FeetScreenPos;
		if (!ToScreen(Entity->GetAbsOrigin(), FeetScreenPos)) continue;

		if (Settings.Snaplines)
		{
			SetColor(Settings.SnaplineColor);
			I->Surface->DrawLine(W / 2, H, FeetScreenPos.X, FeetScreenPos.Y);
		}

		matrix3x4_t Bones[128];
		Entity->SetupBones(Bones, 128, I->GlobalVars->CurrentTime);

		auto HeadPos = Bones[8].GetOrigin();
		HeadPos.Z += 10.f;
		Vector HeadScreenPos;
		I->DebugOverlay->ScreenPosition(HeadPos, HeadScreenPos);

		const float BoxHeight = FeetScreenPos.Y - HeadScreenPos.Y;
		const float Left = HeadScreenPos.X - BoxHeight * 0.3f;
		const float Right = HeadScreenPos.X + BoxHeight * 0.3f;

		if (Settings.Box)
		{
			SetColor(Settings.BoxColor);
			I->Surface->DrawOutlinedRect(Left, HeadScreenPos.Y, Right, FeetScreenPos.Y);
		}

		if (Settings.HealthBar)
		{
			const float HealthPerc = std::clamp(Entity->GetHealth() / 100.f, 0.f, 1.f);
			I->Surface->DrawSetColor(0, 255, 0, 255);
			I->Surface->DrawLine(Left - 8, FeetScreenPos.Y, Left - 8, FeetScreenPos.Y - BoxHeight * HealthPerc);
		}

		// the kill feed icon of the gun in their hands, centred under the box
		if (Settings.WeaponIcon)
			if (CEntity* Weapon = Entity->GetActiveWeapon())
				if (const char* Name = WeaponIcon(Weapon->GetItemDefinitionIndex()))
					Building.Icons.push_back({ IconDir + Name + ".svg", (Left + Right) * 0.5f, FeetScreenPos.Y + 4.f, 14.f, Pack(Settings.WeaponIconColor), true });

		if (Settings.BombCarrier && i == CarrierIndex)
			Building.Icons.push_back({ IconDir + "c4.svg", Right + 4.f, HeadScreenPos.Y, 16.f, Pack(Settings.Bomb.Color), false });
	}
}

void Visuals::BombESP()
{
	const auto& S = GetConfig()->ESP.Bomb;
	auto I = GetInterfaces();
	const float Curtime = I->GlobalVars->CurrentTime;

	if (Dropped)
	{
		Vector Screen;
		if (ToScreen(Dropped->GetAbsOrigin(), Screen))
		{
			Building.Icons.push_back({ IconDir + "c4.svg", Screen.X, Screen.Y - 18.f, 18.f, Pack(S.Color), true });
			Building.Texts.push_back({ "C4", Screen.X, Screen.Y + 2.f, Pack(S.Color), true });
		}
	}

	if (!Planted) return;

	const float Left = Planted->C4Blow() - Curtime;
	if (Left <= 0.f) return;

	CEntity* Defuser = I->EntityList->GetClientEntityFromHandle(Planted->C4Defuser());
	const float DefuseEnd = Planted->C4DefuseCountDown();
	const bool InTime = DefuseEnd < Planted->C4Blow();

	BombPanel& P = Building.Bomb;
	P.Show = S.Timer;
	P.Site = Planted->C4Site();
	P.Left = Left;
	P.Length = (std::max)(1.f, Planted->C4TimerLength());
	P.Defusing = Defuser != nullptr;
	P.DefuseLeft = (std::max)(0.f, DefuseEnd - Curtime);
	P.DefuseLength = (std::max)(1.f, Planted->C4DefuseLength());
	P.InTime = InTime;
	P.Colour = Pack(S.Color);

	CEntity* Local = CEntity::GetLocalPlayer();
	if (S.Damage && Local->IsAlive())
	{
		bool Lethal = false;
		const float Damage = BombDamage(Local, Planted, Lethal);
		P.HasDamage = true;
		P.Damage = static_cast<int>(Damage);
		P.Lethal = Lethal;
	}

	// in the world: the icon, the site and the time; the defuse under it
	Vector Screen;
	if (!ToScreen(Planted->GetAbsOrigin(), Screen)) return;

	const std::uint32_t TimeColour = Left > 10.f ? Pack(S.Color) : Left > 5.f ? IM_COL32(255, 150, 40, 255) : IM_COL32(255, 60, 60, 255);
	char Line[64];
	std::snprintf(Line, sizeof(Line), "%c  %.1f s", P.Site == 1 ? 'B' : 'A', Left);

	Building.Icons.push_back({ IconDir + "c4.svg", Screen.X, Screen.Y - 22.f, 20.f, Pack(S.Color), true });
	Building.Texts.push_back({ Line, Screen.X, Screen.Y, TimeColour, true });

	if (P.Defusing)
	{
		std::snprintf(Line, sizeof(Line), "defusing %.1f s", P.DefuseLeft);
		Building.Texts.push_back({ Line, Screen.X, Screen.Y + 15.f, InTime ? IM_COL32(80, 220, 120, 255) : IM_COL32(255, 60, 60, 255), true });
	}
}

void Visuals::Draw()
{
	std::lock_guard Lock(ReadyLock);
	if (Ready.Icons.empty() && Ready.Texts.empty() && !Ready.Bomb.Show) return;

	GameAssets::Start();
	ImDrawList* D = ImGui::GetBackgroundDrawList();

	// width / height of each icon, read from its texture once
	static std::unordered_map<std::string, float> Aspect;

	for (const Icon& Ic : Ready.Icons)
	{
		const int RasterH = static_cast<int>(Ic.H * 2.f);   // drawn at half size: smooth edges
		const std::uint64_t Tex = GameAssets::Icon(Ic.Path, RasterH);
		if (!Tex) continue;

		float& A = Aspect[Ic.Path];
		if (A <= 0.f)
		{
			D3DSURFACE_DESC Desc{};
			auto* T = reinterpret_cast<IDirect3DTexture9*>(static_cast<std::uintptr_t>(Tex));
			A = SUCCEEDED(T->GetLevelDesc(0, &Desc)) && Desc.Height ? static_cast<float>(Desc.Width) / Desc.Height : 1.f;
		}

		const float W = Ic.H * A;
		const float X = Ic.Centre ? Ic.X - W * 0.5f : Ic.X;
		const ImTextureID Id = (ImTextureID)(Tex);
		const auto Shadow = IM_COL32(0, 0, 0, (std::min)(160u, Ic.Colour >> IM_COL32_A_SHIFT));
		D->AddImage(Id, ImVec2(X + 1.f, Ic.Y + 1.f), ImVec2(X + W + 1.f, Ic.Y + Ic.H + 1.f), ImVec2(0, 0), ImVec2(1, 1), Shadow);
		D->AddImage(Id, ImVec2(X, Ic.Y), ImVec2(X + W, Ic.Y + Ic.H), ImVec2(0, 0), ImVec2(1, 1), Ic.Colour);
	}

	for (const Text& T : Ready.Texts)
	{
		const ImVec2 Size = ImGui::CalcTextSize(T.Str.c_str());
		const float X = T.Centre ? T.X - Size.x * 0.5f : T.X;
		const auto Shadow = IM_COL32(0, 0, 0, (std::min)(200u, T.Colour >> IM_COL32_A_SHIFT));
		D->AddText(ImVec2(X + 1.f, T.Y + 1.f), Shadow, T.Str.c_str());
		D->AddText(ImVec2(X, T.Y), T.Colour, T.Str.c_str());
	}

	// top of the screen: site and time left, the defuse, and what it would do to you
	const BombPanel& P = Ready.Bomb;
	if (!P.Show) return;

	const ImVec2 Screen = ImGui::GetIO().DisplaySize;
	const float W = 280.f, X = (Screen.x - W) * 0.5f, Line = ImGui::GetTextLineHeight();
	float Y = 70.f;
	const float H = 14.f + Line + 10.f + (P.Defusing ? Line + 12.f : 0.f) + (P.HasDamage ? Line + 4.f : 0.f);

	D->AddRectFilled(ImVec2(X - 10.f, Y - 8.f), ImVec2(X + W + 10.f, Y + H), IM_COL32(12, 12, 16, 170), 6.f);

	char Buf[96];
	std::snprintf(Buf, sizeof(Buf), "Bomb %c   %.1f s", P.Site == 1 ? 'B' : 'A', P.Left);
	D->AddText(ImVec2(X, Y), P.Colour, Buf);
	Y += Line + 3.f;

	auto Bar = [&](float Frac, std::uint32_t Col)
	{
		D->AddRectFilled(ImVec2(X, Y), ImVec2(X + W, Y + 5.f), IM_COL32(255, 255, 255, 40), 2.f);
		D->AddRectFilled(ImVec2(X, Y), ImVec2(X + W * std::clamp(Frac, 0.f, 1.f), Y + 5.f), Col, 2.f);
		Y += 11.f;
	};

	const std::uint32_t TimeColour = P.Left > 10.f ? P.Colour : P.Left > 5.f ? IM_COL32(255, 150, 40, 255) : IM_COL32(255, 60, 60, 255);
	Bar(P.Left / P.Length, TimeColour);

	if (P.Defusing)
	{
		const std::uint32_t Col = P.InTime ? IM_COL32(80, 220, 120, 255) : IM_COL32(255, 60, 60, 255);
		std::snprintf(Buf, sizeof(Buf), "Defusing   %.1f s   %s", P.DefuseLeft, P.InTime ? "in time" : "too late");
		D->AddText(ImVec2(X, Y), Col, Buf);
		Y += Line + 3.f;
		Bar(P.DefuseLeft / P.DefuseLength, Col);
	}

	if (P.HasDamage)
	{
		if (P.Lethal) std::snprintf(Buf, sizeof(Buf), "You: LETHAL (%d)", P.Damage);
		else if (P.Damage > 0) std::snprintf(Buf, sizeof(Buf), "You: -%d HP", P.Damage);
		else std::snprintf(Buf, sizeof(Buf), "You: safe");
		D->AddText(ImVec2(X, Y), P.Lethal ? IM_COL32(255, 60, 60, 255) : IM_COL32(220, 220, 220, 255), Buf);
	}
}
