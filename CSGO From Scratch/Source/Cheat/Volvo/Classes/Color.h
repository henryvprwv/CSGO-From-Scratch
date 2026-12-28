#pragma once
#include <cstdint>

class Color
{
public:
	std::uint8_t R, G, B, A;

	static const Color White;
	static const Color Black;
	static const Color Red;
	static const Color Green;
	static const Color Blue;
};

inline const Color Color::White{ 255, 255, 255, 255 };
inline const Color Color::Black{ 0, 0, 0, 255 };
inline const Color Color::Red{ 255, 0, 0, 255 };
inline const Color Color::Green{ 0, 255, 0, 255 };
inline const Color Color::Blue{ 0, 0, 255, 255 };