#include "FrameStageNotify.h"

#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/CEntity.h>
#include <Volvo/Interfaces/IInput.h>
#include <Features/AntiAim/AntiAim.h>
#include <Features/Misc/Misc.h>
#include <Features/Movement/FakeDuck.h>
#include <Features/Thirdperson/Thirdperson.h>
#include <Features/Visuals/Chams.h>
#include <Features/Visuals/Removals.h>
#include <Features/Visuals/FovChanger.h>
#include <Features/Visuals/WorldVisuals.h>
#include <Features/Visuals/Weather.h>
#include <Features/Skins/SkinChanger.h>

// What happens inside FRAME_RENDER_START (CHLClient::FrameStageNotify -> OnRenderStart), in order:
//
//   1. CInput::CAM_Think. With sv_cheats 0 and sv_allow_thirdperson 0 it calls CAM_ToFirstPerson()
//      whenever m_fCameraInThirdPerson is set: clears it and runs UpdateVisibilityAllEntities(),
//      which takes the local player out of the render lists (in_camera.cpp).
//   2. C_BaseAnimating::UpdateClientSideAnimations: poses the local model from
//      EyeAngles() = pl.v_angle (c_cs_player.cpp, UpdateClientSideAnimation).
//   3. CViewRender::OnRenderStart -> SetUpView -> C_CSPlayer::CalcView -> CalcPlayerView: the
//      first-person camera angles are pl.v_angle too. Then ClientModeShared::OverrideView, which
//      in thirdperson replaces them with CInput's camera offset (our Thirdperson hook sets that).
//
// pl.v_angle holds whatever command prediction ran last (CPrediction::RunCommand copies
// ucmd->viewangles into it), so after re-prediction it holds the anti-aim angles.
//
// So, before the original:
//   - pl.v_angle = the real view angles, or in thirdperson the angles the server has (the model
//     shows the anti-aim, the camera comes from the camera offset and doesn't follow them)
//   - our own thirdperson flag is cleared so CAM_Think has nothing to undo; OverrideView (step 3)
//     sets it again before anything is drawn
// and after it pl.v_angle goes back to the real view angles.
void __fastcall FrameStageNotifyHook(void* This, void* Edx, int Stage)
{
	GetSkinChanger()->OnFrameStage(Stage);

	auto I = GetInterfaces();
	CEntity* Local = nullptr;
	Vector View{};
	bool Touched = false;
	float DuckAmount = 0.f;
	bool DuckTouched = false;

	if (Stage == FRAME_RENDER_START)
	{
		GetChams()->OnRenderStart();
		GetMisc()->EmitBulletTracers();
		GetWorldVisuals()->OnRenderStart();
	}

	if (Stage == FRAME_RENDER_START && I->Engine->IsInGame())
	{
		const bool OurThirdperson = GetThirdperson()->IsActive();
		const bool Thirdperson = I->Input && (I->Input->CameraInThirdPerson || OurThirdperson);

		Local = CEntity::GetLocalPlayer();
		if (Local && Local->IsAlive())
		{
			View = I->Engine->GetViewAngles();

			Vector Sent;
			Local->ViewAngles() = (Thirdperson && GetAntiAim()->GetSentAngles(Sent)) ? Sent : View;
			Touched = true;

			// fake duck: the model animates (step 2) from m_flDuckAmount, which is the predicted one going
			// up and down inside every batch. Pose it with what the server shows others instead.
			float Shown;
			if (GetFakeDuck()->GetSentAmount(Shown))
			{
				DuckAmount = Local->GetDuckAmount();
				Local->GetDuckAmount() = Shown;
				DuckTouched = true;
			}
		}

		if (OurThirdperson && I->Input)
			I->Input->CameraInThirdPerson = false;

		GetRemovals()->OnRenderStartBefore();
		GetFovChanger()->OnRenderStartBefore();
	}
	else if (Stage == FRAME_RENDER_END)
		GetRemovals()->OnRenderEndBefore();

	FrameStageNotifyOriginal(This, Stage);

	if (Stage == FRAME_NET_UPDATE_END)
		GetMisc()->UpdateAutoBuy();

	if (Stage == FRAME_RENDER_START)
	{
		GetRemovals()->OnRenderStartAfter();
		GetFovChanger()->OnRenderStartAfter();
		// OverrideView has now supplied the actual first/third-person camera.
		GetWeather()->OnFrameStage(Stage);
	}

	if (Touched)
		Local->ViewAngles() = View;
	if (DuckTouched)
		Local->GetDuckAmount() = DuckAmount;
}
