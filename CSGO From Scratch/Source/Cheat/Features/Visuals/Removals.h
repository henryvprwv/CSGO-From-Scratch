#pragma once

#include <Volvo/Classes/Vector.h>

class IMaterial;

// Removes screen effects. Where each one comes from (2019 source, checked against this build):
//   flash        C_CSPlayer::m_flFlashMaxAlpha caps the white overlay: held at 0
//   smoke        particles use the particle/vistasmokev1/* materials: no-draw.
//                The grey screen overlay (CCSViewRender::RenderSmokeOverlay) only draws while
//                g_SmokeGrenadeHandles.Count() > 0: zeroed while the frame renders, put back after
//   scope        the black overlay is drawn by CHudScope::Paint: hooked and skipped (Hooks/HudScope);
//                the blur is the dev/scope_bluroverlay material: no-draw
//   recoil       CalcPlayerView adds m_viewPunchAngle and m_aimPunchAngle to the camera: zeroed
//                for the render stage only, so aiming / prediction still see the real values
class Removals
{
public:
	void OnRenderStartBefore();   // FRAME_RENDER_START, before the game's handler
	void OnRenderStartAfter();    // FRAME_RENDER_START, after it (the frame renders next)
	void OnRenderEndBefore();     // FRAME_RENDER_END, before the game's handler

	void DrawScopeLines();
	void Shutdown();              // un-hide the smoke and scope blur materials

private:
	void SetMaterials(bool NoSmoke, bool NoScopeBlur);

	IMaterial* SmokeMaterials[4] = {};
	IMaterial* ScopeBlur = nullptr;
	bool MaterialsSearched = false;
	bool SmokeHidden = false;
	bool BlurHidden = false;

	bool FlashZeroed = false;

	int* SmokeCount = nullptr;
	bool SmokeCountSearched = false;
	int SavedSmokeCount = 0;
	bool SmokeCountZeroed = false;

	bool PunchZeroed = false;
	Vector SavedViewPunch{};
	Vector SavedAimPunch{};
};

Removals* GetRemovals();
