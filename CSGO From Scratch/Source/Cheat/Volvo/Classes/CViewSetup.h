#pragma once

#include <cstddef>

#include <Volvo/Classes/Vector.h>

// CS:GO CViewSetup (public/view_shared.h). Only some fields are named here; the padding
// keeps fov at +0xB0, which is where IClientMode::OverrideView and the renderer expect it.
class CViewSetup
{
public:
	int x;
	int m_nUnscaledX;
	int y;
	int m_nUnscaledY;
	int width;
	int m_nUnscaledWidth;
	int height;
	int m_nUnscaledHeight;

	bool m_bOrtho;
	char Pad0[3];
	float m_OrthoLeft;
	float m_OrthoTop;
	float m_OrthoRight;
	float m_OrthoBottom;

	bool m_bCustomViewMatrix;
	char Pad1[3];
	float m_matCustomViewMatrix[12];

	bool m_bCustomProjMatrix;
	char Pad2[3];
	float m_matCustomProjMatrix[16];

	const void* m_pCSMVolumeCuller;

	float fov;
	float fovViewmodel;
	Vector origin;
	Vector angles;
	float zNear;
	float zFar;
	float zNearViewmodel;
	float zFarViewmodel;
	float m_flAspectRatio;
};

static_assert(offsetof(CViewSetup, fov) == 0xB0, "CViewSetup::fov must match the game's layout");
