#pragma once

#include "Vector.h"

struct matrix3x4_t
{
	float m_flMatVal[3][4];

	matrix3x4_t() {}
	matrix3x4_t(
		float m00, float m01, float m02, float m03,
		float m10, float m11, float m12, float m13,
		float m20, float m21, float m22, float m23)
	{
		m_flMatVal[0][0] = m00;	m_flMatVal[0][1] = m01; m_flMatVal[0][2] = m02; m_flMatVal[0][3] = m03;
		m_flMatVal[1][0] = m10;	m_flMatVal[1][1] = m11; m_flMatVal[1][2] = m12; m_flMatVal[1][3] = m13;
		m_flMatVal[2][0] = m20;	m_flMatVal[2][1] = m21; m_flMatVal[2][2] = m22; m_flMatVal[2][3] = m23;
	}

	Vector GetOrigin(void) const
	{
		Vector vecRet(m_flMatVal[0][3], m_flMatVal[1][3], m_flMatVal[2][3]);
		return vecRet;
	}
};

class VMatrix
{
public:

	VMatrix();
	VMatrix(
		Vector m00, Vector m01, Vector m02, Vector m03,
		Vector m10, Vector m11, Vector m12, Vector m13,
		Vector m20, Vector m21, Vector m22, Vector m23,
		Vector m30, Vector m31, Vector m32, Vector m33
	);

	// Creates a matrix where the X axis = forward
	// the Y axis = left, and the Z axis = up
	VMatrix(const Vector& forward, const Vector& left, const Vector& up);

	float m[4][4];
};	