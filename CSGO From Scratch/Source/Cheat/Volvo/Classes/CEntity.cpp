#include <Volvo/Classes/CEntity.h>
#include <Core/Interfaces/Interfaces.h>

CEntity* CEntity::GetLocalPlayer() noexcept
{
	CEntity* pLocal = GetInterfaces()->EntityList->GetClientEntity(GetInterfaces()->Engine->GetLocalPlayer());
	if (!pLocal) return nullptr;

	return pLocal;
}

std::vector<std::byte> Buffer;

void CEntity::SaveData()
{
	datamap_t* PredDescMap = this->GetPredDescMap();

	if (!PredDescMap || !PredDescMap->m_pOptimizedDataMap || PredDescMap->m_nPackedSize <= 0) return;

	Buffer.resize(static_cast<std::size_t>(PredDescMap->m_nPackedSize));

	if (!CopyPredictionData(PredDescMap, this, Buffer, false))
		GetInterfaces()->ConVar->ConsolePrintf("%s\n", "Failed to save player data!");
}

void CEntity::RestoreData()
{
	datamap_t* PredDescMap = this->GetPredDescMap();

	if (!PredDescMap || !PredDescMap->m_pOptimizedDataMap || PredDescMap->m_nPackedSize <= 0) return;

	Buffer.resize(static_cast<std::size_t>(PredDescMap->m_nPackedSize));

	if (!CopyPredictionData(PredDescMap, this, Buffer, true))
		GetInterfaces()->ConVar->ConsolePrintf("%s\n", "Failed to restore player data!");
}

bool CEntity::GetAttachment(Vector& Origin)
{
	const std::uint32_t ViewModelHandle = this->GetViewModelHandle();
	CEntity* ViewModel = GetInterfaces()->EntityList->GetClientEntityFromHandle(ViewModelHandle);

	const std::uint32_t WeaponHandle = ViewModel->GetOwningWeaponHandle();
	CEntity* Weapon = GetInterfaces()->EntityList->GetClientEntityFromHandle(WeaponHandle);

	const int Attachment = Weapon->GetMuzzleAttachmentIndex_1stPerson(ViewModel);

	return ViewModel->GetAttachment(Attachment, Origin);
}