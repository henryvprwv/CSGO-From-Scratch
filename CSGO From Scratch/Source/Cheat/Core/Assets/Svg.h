#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Just enough SVG to draw the game's own equipment icons (materials/panorama/images/icons/equipment/*.svg,
// the kill feed silhouettes): filled <path> (M L H V C S Q T Z, absolute and relative), <polygon>,
// <polyline> and <rect> (with a matrix() / translate() transform on the element), fill-opacity and
// fill-rule. Strokes, <image>, <symbol> / <defs> content and group transforms are skipped.
namespace Svg
{
	// White image, coverage in alpha, BGRA rows. Height in pixels; the width follows the viewBox.
	bool Rasterize(const std::string& Text, int Height, int& OutW, int& OutH, std::vector<std::uint8_t>& OutBgra);
}
