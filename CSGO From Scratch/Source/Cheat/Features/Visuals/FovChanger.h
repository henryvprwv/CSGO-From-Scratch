#pragma once

class CViewSetup;

// Overrides the first-person camera FOV from IClientMode::OverrideView, and (override zoom) the scope zoom.
class FovChanger
{
public:
	void OnOverrideView(CViewSetup* Setup);   // after the original, before the game derives fovViewmodel

	// Override zoom, around FRAME_RENDER_START: the scoped mouse sensitivity is
	// sensitivity * GetFOV() / default fov (CViewRender::OnRenderStart, after SetUpView), and GetFOV()
	// lerps m_iFOVStart -> m_iFOV. Both are set to our zoom (as a share of the default fov) for the
	// frame, so the mouse slows down exactly as much as our picture zooms; put back after.
	void OnRenderStartBefore();
	void OnRenderStartAfter();

private:
	float Current = -1.f;   // override zoom: the eased fov, -1 = start from the target
	float CurrentBase = 90.f;
	bool Faked = false;
	int SavedFov = 0, SavedFovStart = 0;
};

FovChanger* GetFovChanger();
