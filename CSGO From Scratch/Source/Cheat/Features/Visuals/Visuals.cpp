#include "Visuals.h"

#include <Volvo/Classes/CEntity.h>
#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CClientClass.h>
#include <Features/Prediction/Prediction.h>
#include <format>

Visuals* GetVisuals()
{
	static Visuals GVisuals{};
	return &GVisuals;
}

void Visuals::OnPaintTraverse()
{
	this->ESP();
	this->BombInfo();
	this->DrawImpactPos();
}

void Visuals::OnCreateMove(CUserCmd* Cmd)
{
	this->ImpactPos = GetPrediction()->PredictPositionAtCondition(Cmd, FL_ONGROUND, -1.f);
}

std::pair <const char*, const char*> BoneConnections[] 
{
	{ "head_0", "neck_0"}, // neck
	{ "neck_0", "arm_upper_R"}, // right arm		
	{ "arm_upper_R", "arm_lower_R"},
	{ "arm_lower_R", "hand_R"},
	{ "neck_0", "arm_upper_L",}, // left arm
	{ "arm_upper_L", "arm_lower_L"},
	{ "arm_lower_L", "hand_L" },
	{ "neck_0", "spine_2"}, // spine
	{ "spine_2", "pelvis"},
	{ "pelvis", "leg_upper_R" }, // right leg
	{ "leg_upper_R", "leg_lower_R" },
	{ "leg_lower_R", "ankle_R" },
	{ "pelvis", "leg_upper_L" }, // right leg
	{ "leg_upper_L", "leg_lower_L" },
	{ "leg_lower_L", "ankle_L" },
};

void Visuals::ESP()
{
	if (!GetInterfaces()->Engine->IsInGame()) return;

	auto I = GetInterfaces();

	auto pLocal = CEntity::GetLocalPlayer();

	auto LocalPos = pLocal->GetAbsOrigin();

	for (int i = 1; i < 64; i++)
	{
		auto Entity = I->EntityList->GetClientEntity(i);
		if (!Entity || !Entity->IsAlive() || Entity == pLocal || Entity->GetTeam() == pLocal->GetTeam() || Entity->IsDormant()) continue;

		auto EntityFeetPos = Entity->GetAbsOrigin();

		Vector FeetScreenPos;
		if (I->DebugOverlay->ScreenPosition(EntityFeetPos, FeetScreenPos)) continue; // returns true if pos is out of fov

		int W, H;
		I->Engine->GetScreenSize(W, H);

		I->Surface->DrawSetColor(Color::White);
		I->Surface->DrawLine(W / 2, H, FeetScreenPos.X, FeetScreenPos.Y);

		matrix3x4_t Bones[128];
		Entity->SetupBones(Bones, 128, I->GlobalVars->CurrentTime);

		auto HeadPos = Bones[8].GetOrigin();
		HeadPos.Z += 10.f;
		Vector HeadScreenPos;
		I->DebugOverlay->ScreenPosition(HeadPos, HeadScreenPos);

		float BoxHight = FeetScreenPos.Y - HeadScreenPos.Y;
		float Left = HeadScreenPos.X - BoxHight * 0.3;
		float Right = HeadScreenPos.X + BoxHight * 0.3;

		I->Surface->DrawOutlinedRect(Left, HeadScreenPos.Y, Right, FeetScreenPos.Y);

		float HealthPerc = Entity->GetHealth() / 100.f;

		I->Surface->DrawSetColor(Color::Green);

		I->Surface->DrawLine(Left - 8, FeetScreenPos.Y, Left - 8, FeetScreenPos.Y - BoxHight * HealthPerc);

		I->Surface->DrawSetColor(Color::White);

		for (const auto& [A, B] : BoneConnections) {
			Vector ScreenPosA;
			if (I->DebugOverlay->ScreenPosition(Bones[Entity->GetBone(A)].GetOrigin(), ScreenPosA)) continue;
			Vector ScreenPosB;								  
			if (I->DebugOverlay->ScreenPosition(Bones[Entity->GetBone(B)].GetOrigin(), ScreenPosB)) continue;
		
			I->Surface->DrawLine(ScreenPosA, ScreenPosB);
		}
	}
}

void Visuals::BombInfo()
{
	static int BombIndex = -1;
	if (!GetInterfaces()->Engine->IsInGame()) BombIndex = -1;

	CEntity* pLocal = CEntity::GetLocalPlayer();

	if (BombIndex == -1)
	{
		for (int i = 64; i < 1028; i++)
		{
			CEntity* Entity = GetInterfaces()->EntityList->GetClientEntity(i);

			if (!Entity || Entity->GetClientClass()->ClassID != CClientClass::CPlantedC4) continue;

			CEntity* Bomb = Entity;

			if (!Bomb->IsTicking()) continue;

			Vector Pos = Bomb->GetAbsOrigin();
			float BlowTime = Bomb->BlowTime();
			int Site = Bomb->BombSite();

			Vector BombScreenPos;
			if (GetInterfaces()->DebugOverlay->ScreenPosition(Pos, BombScreenPos)) continue;

			float TimeLeft = BlowTime - GetInterfaces()->GlobalVars->CurrentTime;

			std::wstring TimeLeftStr = std::format(L"{:.1f}", TimeLeft);

			Color TimeClr = Color::White;

			auto* Defuser = GetInterfaces()->EntityList->GetClientEntityFromHandle(Bomb->GetDefuser());

			bool CanDefuse;

			if (Defuser)
			{
				CanDefuse = Bomb->DefuseEndTime() <= BlowTime;
			}
			else
			{
				float DefuseTime = 5.f;

				if (pLocal->GetTeam() == 3 && !pLocal->HasDefuseKit())
					DefuseTime = 10.f;

				CanDefuse = TimeLeft >= DefuseTime;
			}

			if (pLocal->GetTeam() == 3) TimeClr = CanDefuse ? Color::Green : Color::Red;
			else if (pLocal->GetTeam() == 2)  TimeClr = CanDefuse ? Color::Red : Color::Green;

			if (TimeLeft >= 0) GetInterfaces()->Surface->DrawPrintText(BombScreenPos, TimeLeftStr, TimeClr);

			std::wstring SiteStr = L"B";
			if (Site != 1) SiteStr = L"A";

			GetInterfaces()->Surface->DrawPrintText({ BombScreenPos.X, BombScreenPos.Y + 15, 0 }, SiteStr);
		}
	}
}

void Visuals::DrawImpactPos()
{
	auto* Local = CEntity::GetLocalPlayer();
	if (!Local || !Local->IsAlive())
		return;

	const auto MoveType = Local->GetMoveType();
	if ((Local->GetFlags() & FL_ONGROUND) || MoveType == MOVETYPE_LADDER || MoveType == MOVETYPE_NOCLIP)
		return;

	auto* I = GetInterfaces();

	auto Pos = ImpactPos;

	const Vector Min = Pos + Local->GetCollisionMins();
	const Vector Max = Pos + Local->GetCollisionMaxs();

	Vector Screen[8];

	for (int i = 0; i < 8; ++i)
	{
		const Vector Corner{
			(i & 1) ? Max.X : Min.X,
			(i & 2) ? Max.Y : Min.Y,
			(i & 4) ? Max.Z : Min.Z
		};

		if (I->DebugOverlay->ScreenPosition(Corner, Screen[i]))
			return;
	}

	constexpr int Edges[][2]{
		{ 0, 1 },{ 1, 3 },{ 3, 2 },{ 2, 0 }, 
		{ 4, 5 },{ 5, 7 },{ 7, 6 },{ 6, 4 }, 
		{ 0, 4 },{ 1, 5 },{ 2, 6 },{ 3, 7 }  
	};

	I->Surface->DrawSetColor(Color::White);

	for (const auto& Edge : Edges)
		I->Surface->DrawLine(Screen[Edge[0]], Screen[Edge[1]]);
}

/*
	float flBombDamage = 500.0f;
	if ( g_pMapInfo )
		flBombDamage = g_pMapInfo->m_flBombRadius;
	float flBombRadius = flBombDamage * 3.5f;
	Msg( "Bomb Damage is %.0f, Radius is %.0f\n", flBombDamage, flBombRadius );
*/