#include "Menu.h"

#include <Core/Interfaces/Interfaces.h>
#include "Tabs/Tabs.h"

Menu* GetMenu()
{
	static Menu GMenu;
	return &GMenu;
}

void Menu::OnRender()
{
    static bool WasOpen = false;

    if (this->IsOpen != WasOpen)  GetMemory()->Call<void>(GetInterfaces()->InputSystem, 39);

    GetMemory()->Call<void>(GetInterfaces()->InputSystem, 11, !this->IsOpen);
    WasOpen = this->IsOpen;

    if (!this->IsOpen) return;

    ImGui::Begin("hi");
    ImGui::TextUnformatted("test");
    ImGui::End();
}