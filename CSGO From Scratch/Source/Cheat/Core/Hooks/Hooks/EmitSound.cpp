#include "EmitSound.h"

#include <Features/Prediction/Prediction.h>
#include <Core/Interfaces/Interfaces.h>

int __stdcall EmitSoundHook(void* filter, int iEntIndex, int iChannel, const char* pSoundEntry, int nSoundEntryHash, const char* pSample, 
	float flVolume, float flAttenuation, int nSeed, int iFlags, int iPitch, const Vector* pOrigin, const Vector* pDirection, void* pUtlVecOrigins, 
	bool bUpdatePositions, float soundtime, int speakerentity, const void* params)
{
	if (GetPrediction()->ShouldSupressSounds()) return 0;

	return EmitSoundOriginal(GetInterfaces()->SoundClient, filter, iEntIndex, iChannel, pSoundEntry, nSoundEntryHash, pSample, flVolume, 
		flAttenuation, nSeed, iFlags, iPitch, pOrigin, pDirection, pUtlVecOrigins, bUpdatePositions, soundtime, speakerentity, params);
}
