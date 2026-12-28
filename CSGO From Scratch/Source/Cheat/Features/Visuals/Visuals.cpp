#include "Visuals.h"

#include <Volvo/Classes/CEntity.h>
#include <Core/Interfaces/Interfaces.h>

Visuals* GetVisuals()
{
	static Visuals GVisuals{};
	return &GVisuals;
}

void Visuals::OnPaintTraverse()
{
	this->ESP();
}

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

		GetInterfaces()->Surface->DrawSetColor(255, 255, 255, 255);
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

		GetInterfaces()->Surface->DrawSetColor(255, 255, 255, 255);
		GetInterfaces()->Surface->DrawOutlinedRect(Left, HeadScreenPos.Y, Right, FeetScreenPos.Y);

		float HealthPerc = Entity->GetHealth() / 100.f;

		GetInterfaces()->Surface->DrawSetColor(0, 255, 0, 255);

		GetInterfaces()->Surface->DrawLine(Left - 8, FeetScreenPos.Y, Left - 8, FeetScreenPos.Y - BoxHight * HealthPerc);
	}
}
