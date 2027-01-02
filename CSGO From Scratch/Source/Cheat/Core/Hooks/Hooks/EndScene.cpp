#include "EndScene.h"

#include <ImGui/imgui.h>
#include <ImGui/imgui_impl_dx9.h>
#include <ImGui/imgui_impl_win32.h>

#include <Core/Cheat Manager/Cheat Manager.h>

HRESULT __stdcall EndSceneHook(IDirect3DDevice9* Device)
{
	static bool Initialized = false;

	if (!Initialized)
	{
		D3DDEVICE_CREATION_PARAMETERS Params{};
		if (FAILED(Device->GetCreationParameters(&Params))) return EndSceneOriginal(Device);

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();

		if (!ImGui_ImplWin32_Init(Params.hFocusWindow))
		{
			ImGui::DestroyContext();
			return EndSceneOriginal(Device);
		}

		if (!ImGui_ImplDX9_Init(Device))
		{
			ImGui_ImplWin32_Shutdown();
			ImGui::DestroyContext();
			return EndSceneOriginal(Device);
		}

		Initialized = true;
	}

	ImGui_ImplDX9_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	GetCheatManager()->OnRender();

	ImGui::Render();
	ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());

	return EndSceneOriginal(Device);
}
