#include <Volvo/Classes/CEntity.h>
#include <Core/Interfaces/Interfaces.h>

CEntity* CEntity::GetLocalPlayer() noexcept
{
	auto pLocal = GetInterfaces()->EntityList->GetClientEntity(GetInterfaces()->Engine->GetLocalPlayer());
	if (!pLocal) return nullptr;

	return pLocal;
}

bool CEntity::GetAttachment(Vector& Origin)
{
	const auto ViewModelHandle = this->GetViewModelHandle();
	auto* ViewModel = GetInterfaces()->EntityList->GetClientEntityFromHandle(ViewModelHandle);

	const auto WeaponHandle = ViewModel->GetOwningWeaponHandle();
	auto* Weapon = GetInterfaces()->EntityList->GetClientEntityFromHandle(WeaponHandle);

	const int Attachment = Weapon->GetMuzzleAttachmentIndex_1stPerson(ViewModel);

	return ViewModel->GetAttachment(Attachment, Origin);
}