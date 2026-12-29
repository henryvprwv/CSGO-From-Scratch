#include "Visuals.h"

#include <Volvo/Classes/CEntity.h>
#include <Core/Interfaces/Interfaces.h>
#include <span>

Visuals* GetVisuals()
{
	static Visuals GVisuals{};
	return &GVisuals;
}

void Visuals::OnPaintTraverse()
{
	this->ESP();
}

// FIXME all fucking agents have different bones 
// kill me

std::pair <int, int> BoneConnectionsCT[] 
{
	{ 8, 7 }, // neck
	{ 7, 41 }, // right arm		
	{ 41, 42 },
	{ 42, 44 },
	{ 7, 11, }, // left arm
	{ 11, 12 },
	{ 12, 13 },
	{ 7, 5 }, // spine
	{ 5, 0 },
	{ 0, 82 }, // right leg
	{ 82, 78 },
	{ 78, 79 },
	{ 0, 75 }, // left leg
	{ 75, 71 },
	{ 71, 72 },
};

std::pair <int, int> BoneConnectionsT[]
{
	{ 8, 7 }, // neck
	{ 7, 38 }, // right arm
	{ 38, 39 },
	{ 39, 40 },
	{ 7, 10 }, // left arm
	{ 10, 11 },
	{ 11, 12 },
	{ 7, 5 }, // spine
	{ 5, 0 },
	{ 0, 77 }, // right leg
	{ 77, 73 },
	{ 73, 74 },
	{ 0, 70 }, // left leg
	{ 70, 66 },
	{ 66, 67 }
};

void Visuals::ESP()
{
	if (!GetInterfaces()->Engine->IsInGame()) return;

	auto pLocal = CEntity::GetLocalPlayer();

	auto LocalPos = pLocal->GetAbsOrigin();

	for (int i = 1; i < 64; i++)
	{
		auto Entity = GetInterfaces()->EntityList->GetClientEntity(i);
		if (!Entity || !Entity->IsAlive() || Entity == pLocal || Entity->GetTeam() == pLocal->GetTeam() || Entity->IsDormant()) continue;

		auto EntityFeetPos = Entity->GetAbsOrigin();

		Vector FeetScreenPos;
		if (GetInterfaces()->DebugOverlay->ScreenPosition(EntityFeetPos, FeetScreenPos)) continue; // returns true if pos is out of fov

		int W, H;
		GetInterfaces()->Engine->GetScreenSize(W, H);

		GetInterfaces()->Surface->DrawSetColor(Color::White);
		GetInterfaces()->Surface->DrawLine(W / 2, H, FeetScreenPos.X, FeetScreenPos.Y);

		matrix3x4_t Bones[128];
		Entity->SetupBones(Bones, 128, GetInterfaces()->GlobalVars->CurrentTime);

		auto HeadPos = Bones[8].GetOrigin();
		HeadPos.Z += 10.f;
		Vector HeadScreenPos;
		GetInterfaces()->DebugOverlay->ScreenPosition(HeadPos, HeadScreenPos);

		float BoxHight = FeetScreenPos.Y - HeadScreenPos.Y;
		float Left = HeadScreenPos.X - BoxHight * 0.3;
		float Right = HeadScreenPos.X + BoxHight * 0.3;

		GetInterfaces()->Surface->DrawOutlinedRect(Left, HeadScreenPos.Y, Right, FeetScreenPos.Y);

		float HealthPerc = Entity->GetHealth() / 100.f;

		GetInterfaces()->Surface->DrawSetColor(Color::Green);

		GetInterfaces()->Surface->DrawLine(Left - 8, FeetScreenPos.Y, Left - 8, FeetScreenPos.Y - BoxHight * HealthPerc);

		GetInterfaces()->Surface->DrawSetColor(Color::White);
		GetInterfaces()->Surface->DrawSetTextColor(Color::White);

		using Connection = std::pair<int, int>;
		auto Connections = Entity->GetTeam() == 2 ? std::span<const Connection>{BoneConnectionsT} : std::span<const Connection>{ BoneConnectionsCT };

		for (const auto& [A, B] : Connections) {
			Vector ScreenPosA;
			if (GetInterfaces()->DebugOverlay->ScreenPosition(Bones[A].GetOrigin(), ScreenPosA)) continue;
			Vector ScreenPosB;
			if (GetInterfaces()->DebugOverlay->ScreenPosition(Bones[B].GetOrigin(), ScreenPosB)) continue;
		
			GetInterfaces()->Surface->DrawLine(ScreenPosA, ScreenPosB);
		}

		//for (int i = 0; i < 128; i++)
		//{
		//	Vector BoneScreenPos;
		//	if (GetInterfaces()->DebugOverlay->ScreenPosition(Bones[i].GetOrigin(), BoneScreenPos)) continue;
		//	GetInterfaces()->Surface->DrawPrintText(BoneScreenPos, std::to_wstring(i));
		//}
	}
}
