#pragma once

#include <cstddef>
#include <Volvo/Classes/Vector.h>

// CInput (client.dll, game/client/input.h). Only the camera fields of m_PerUser[0] are used.
// Offsets read from this game build's own code:
//   CInput::CAM_IsThirdPerson (vtable 32):   cmp byte ptr [ecx+0A9h], 0      -> m_fCameraInThirdPerson
//   CInput::CAM_GetCameraOffset (vtable 34): mov eax, [ecx+0ACh] / 0B0h / 0B4h -> m_vecCameraOffset
// (the 2019 source layout puts them at 0xA1 / 0xA4; this build has 8 more bytes in front)
class IInput
{
public:
	std::byte Pad0[0xA9];
	bool CameraInThirdPerson;   // 0xA9
	std::byte Pad1[0x2];
	Vector CameraOffset;        // 0xAC: pitch, yaw, distance
};

static_assert(offsetof(IInput, CameraInThirdPerson) == 0xA9);
static_assert(offsetof(IInput, CameraOffset) == 0xAC);
