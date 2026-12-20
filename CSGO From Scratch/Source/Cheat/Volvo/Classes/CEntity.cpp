#include <Volvo/Classes/CEntity.h>
#include <Core/Interfaces/Interfaces.h>
#include <Volvo/Classes/WeaponInfo.h>

CEntity* CEntity::GetLocalPlayer() noexcept
{
	auto pLocal = GetInterfaces()->EntityList->GetClientEntity(GetInterfaces()->Engine->GetLocalPlayer());
	if (!pLocal) return nullptr;

	return pLocal;
}

// GetCSWpnData moved between 460 and 461 across updates. The right one returns a struct whose
// type matches GetWeaponType(), so try both once and remember the one that does.
const CCSWeaponInfo* CEntity::GetWeaponData() noexcept
{
	static int Index = -1;

	if (Index < 0)
	{
		const int Type = GetWeaponType();
		for (const int Candidate : { 461, 460 })
		{
			auto Info = GetMemory()->Call<const CCSWeaponInfo*>(this, Candidate);
			if (Info && Info->Type == Type && Info->Bullets >= 1 && Info->Bullets <= 16)
			{
				Index = Candidate;
				break;
			}
		}
		if (Index < 0) return nullptr;
	}

	return GetMemory()->Call<const CCSWeaponInfo*>(this, Index);
}

const SurfaceData* IPhysicsSurfaceProps::GetSurfaceData(int SurfaceDataIndex) noexcept
{
	return GetMemory()->Call<const SurfaceData*>(this, 5, SurfaceDataIndex);
}
