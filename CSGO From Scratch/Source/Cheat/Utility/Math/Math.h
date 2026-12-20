#pragma once

template< class T, class Y, class X >
inline T Clamp(T const& val, Y const& minVal, X const& maxVal)
{
	if (val < minVal)
		return minVal;
	else if (val > maxVal)
		return maxVal;
	else
		return val;
}

inline float Approach(float target, float value, float speed)
{
	float delta = target - value;

	if (delta > speed)
		value += speed;
	else if (delta < -speed)
		value -= speed;
	else
		value = target;

	return value;
}

template <class T>
inline T Lerp(float flPercent, T const& A, T const& B)
{
	return A + (B - A) * flPercent;
}