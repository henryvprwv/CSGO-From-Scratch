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

	inline Vector TransformDirection(const Vector& V, const matrix3x4_t& M)
	{
		return {
			M.m_flMatVal[0][0] * V.X + M.m_flMatVal[0][1] * V.Y + M.m_flMatVal[0][2] * V.Z,
			M.m_flMatVal[1][0] * V.X + M.m_flMatVal[1][1] * V.Y + M.m_flMatVal[1][2] * V.Z,
			M.m_flMatVal[2][0] * V.X + M.m_flMatVal[2][1] * V.Y + M.m_flMatVal[2][2] * V.Z };
	}

	// bone-space point -> world
	inline Vector Transform(const Vector& P, const matrix3x4_t& M)
	{
		return TransformDirection(P, M) + M.GetOrigin();
	}

	// Distance from a capsule midpoint to its surface along a unit direction.
	inline float CapsuleSurfaceDistance(const Vector& Dir, const Vector& Axis, float HalfLength, float Radius)
	{
		if (HalfLength <= 0.f) return Radius;

		const float Along = std::min(std::abs(Dot(Dir, Axis)), 1.f);
		const float Across = Length(Cross(Dir, Axis));
		if (Radius * Along <= HalfLength * Across && Across > 0.f)
			return Radius / Across;

		const float CapOffset = HalfLength * Across;
		return HalfLength * Along + std::sqrt(std::max(0.f, (Radius - CapOffset) * (Radius + CapOffset)));
	}

	// Entry and exit distances along a ray through a box in hitbox space.
	inline float RayBox(const Vector& Start, const Vector& Dir, float Range, const Vector& Min, const Vector& Max,
		const matrix3x4_t& BoxToWorld, float& Exit)
	{
		const Vector Offset = Start - BoxToWorld.GetOrigin();
		const float Lower[] = { Min.X, Min.Y, Min.Z };
		const float Upper[] = { Max.X, Max.Y, Max.Z };
		float Near = 0.f;
		float Far = Range;
		for (int I = 0; I < 3; ++I)
		{
			const Vector Axis{ BoxToWorld.m_flMatVal[0][I], BoxToWorld.m_flMatVal[1][I], BoxToWorld.m_flMatVal[2][I] };
			const float Origin = Dot(Offset, Axis);
			const float Speed = Dot(Dir, Axis);
			if (std::abs(Speed) < 1e-8f)
			{
				if (Origin < Lower[I] || Origin > Upper[I]) return -1.f;
				continue;
			}

			const float T0 = (Lower[I] - Origin) / Speed;
			const float T1 = (Upper[I] - Origin) / Speed;
			Near = std::max(Near, std::min(T0, T1));
			Far = std::min(Far, std::max(T0, T1));
			if (Near > Far) return -1.f;
		}
		Exit = Far;
		return Near;
	}

	// First contact with the cylinder or either rounded end. Axis and Dir are unit vectors.
	inline float RayCapsuleEntry(const Vector& Start, const Vector& Dir, float Range, const Vector& A,
		const Vector& Axis, float Length, float Radius)
	{
		const Vector Offset = Start - A;
		const float Along = Dot(Offset, Axis);
		const float RadiusSquared = Radius * Radius;
		const Vector FromSegment = Offset - Axis * std::clamp(Along, 0.f, Length);
		if (FromSegment.LengthSqr() <= RadiusSquared) return 0.f;

		const float AxialSpeed = Dot(Dir, Axis);
		const Vector Across = Offset - Axis * Along;
		const Vector AcrossDirection = Dir - Axis * AxialSpeed;
		const float AcrossSpeed = AcrossDirection.LengthSqr();
		if (Length > 0.f && AcrossSpeed > 1e-12f)
		{
			const float ClosestTime = -Dot(Across, AcrossDirection) / AcrossSpeed;
			const Vector ToAxis = Across + AcrossDirection * ClosestTime;
			const float ChordSquared = RadiusSquared - ToAxis.LengthSqr();
			if (ClosestTime >= 0.f && ChordSquared >= 0.f)
			{
				const float Entry = ClosestTime - std::sqrt(ChordSquared / AcrossSpeed);
				const float AxialEntry = Along + AxialSpeed * Entry;
				if (Entry >= 0.f && Entry <= Range && AxialEntry >= 0.f && AxialEntry <= Length)
					return Entry;
			}
		}

		const auto Sphere = [&](const Vector& FromCentre)
		{
			const float ClosestTime = -Dot(FromCentre, Dir);
			if (ClosestTime < 0.f) return -1.f;
			const float ChordSquared = RadiusSquared - (FromCentre + Dir * ClosestTime).LengthSqr();
			if (ChordSquared < 0.f) return -1.f;
			const float Entry = ClosestTime - std::sqrt(ChordSquared);
			return Entry >= 0.f && Entry <= Range ? Entry : -1.f;
		};
		const float First = Sphere(Offset);
		if (Length == 0.f) return First;
		const float Second = Sphere(Offset - Axis * Length);
		return First < 0.f || (Second >= 0.f && Second < First) ? Second : First;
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
