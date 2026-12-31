#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/CEntity.h>

class IMoveHelper
{
public:
	void SetHost(CEntity* Host)
	{
		return GetMemory()->Call<void>(this, 1, Host);
	}
};