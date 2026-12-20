#pragma once

// Camera behind the local player: CInput's own thirdperson camera, switched on from OverrideView.
class Thirdperson
{
public:
	void OnOverrideView();   // ClientModeShared::OverrideView, before the original

	bool IsActive() const { return Active; }

private:
	bool Active = false;
	float Blend = 0.f;   // 0 first person .. 1 full thirdperson distance
};

Thirdperson* GetThirdperson();
