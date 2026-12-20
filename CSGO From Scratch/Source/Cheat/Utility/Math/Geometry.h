#pragma once

#include <algorithm>
#include <cmath>

#include <Volvo/Classes/Vector.h>
#include <Volvo/Classes/Matrix3x4.h>

// Small 3D helpers shared by backtrack and the ragebot (hitbox capsules in bone space -> world).
namespace Geometry
{
	constexpr float Pi = 3.14159265358979323846f;
	constexpr float Rad2Deg = 180.f / Pi;
	constexpr float Deg2Rad = Pi / 180.f;

	inline float Dot(const Vector& A, const Vector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

	inline Vector Cross(const Vector& A, const Vector& B)
	{
		return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X };
	}

	inline float Length(const Vector& V) { return std::sqrt(V.LengthSqr()); }

	inline Vector Normalized(const Vector& V)
	{
		const float L = Length(V);
		return L > 0.f ? V * (1.f / L) : Vector{ 0.f, 0.f, 0.f };
	}

	// bone-space point -> world
	inline Vector Transform(const Vector& P, const matrix3x4_t& M)
	{
		return {
			M.m_flMatVal[0][0] * P.X + M.m_flMatVal[0][1] * P.Y + M.m_flMatVal[0][2] * P.Z + M.m_flMatVal[0][3],
			M.m_flMatVal[1][0] * P.X + M.m_flMatVal[1][1] * P.Y + M.m_flMatVal[1][2] * P.Z + M.m_flMatVal[1][3],
			M.m_flMatVal[2][0] * P.X + M.m_flMatVal[2][1] * P.Y + M.m_flMatVal[2][2] * P.Z + M.m_flMatVal[2][3] };
	}

	// Ray (Start + Dir * t, 0 <= t <= Range, Dir unit length) against a capsule A-B with Radius.
	// Returns t at the closest approach, or a negative number if the ray misses.
	inline float RayCapsule(const Vector& Start, const Vector& Dir, float Range, const Vector& A, const Vector& B, float Radius)
	{
		const Vector U = B - A;
		const Vector W = Start - A;
		const float Bd = Dot(Dir, U), C = Dot(U, U), D = Dot(Dir, W), E = Dot(U, W);

		// closest point on the segment for the infinite line, then the ray point for that, then back
		float S = 0.f;
		const float Den = C - Bd * Bd;
		if (C > 0.f && Den > 1e-6f)
			S = std::clamp((E - Bd * D) / Den, 0.f, 1.f);   // segment parameter

		float T = std::clamp(Bd * S - D, 0.f, Range);         // ray parameter
		if (C > 0.f)
			S = std::clamp(Dot(Start + Dir * T - A, U) / C, 0.f, 1.f);

		const Vector Diff = (Start + Dir * T) - (A + U * S);
		return Diff.LengthSqr() <= Radius * Radius ? T : -1.f;
	}

	// angle in degrees between the direction of AimAngles and the direction from Eye to Point
	inline float AngleTo(const Vector& Eye, const Vector& AimAngles, const Vector& Point)
	{
		Vector Aim;
		Vector::AngleVectors(AimAngles, &Aim);

		Vector To = Normalized(Point - Eye);
		if (To.IsZero()) return 180.f;

		return std::acos(std::clamp(Dot(Aim, To), -1.f, 1.f)) * Rad2Deg;
	}

	// pitch in [-89, 89], yaw in [-180, 180], no roll: what the server accepts
	inline Vector SanitizeAngles(Vector Angles)
	{
		Angles.Clamp();
		Angles.X = std::clamp(Angles.X, -89.f, 89.f);
		Angles.Z = 0.f;
		return Angles;
	}
}
