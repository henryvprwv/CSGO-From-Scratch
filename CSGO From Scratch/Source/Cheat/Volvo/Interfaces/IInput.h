#pragma once

#include <Utility/Memory/Memory.h>

class IInput
{
public:
	void CAM_ToThirdPerson()
	{
		return GetMemory()->Call<void>(this, 35);
	}

	void CAM_ToFirstPerson()
	{
		return GetMemory()->Call<void>(this, 36);
	}
};