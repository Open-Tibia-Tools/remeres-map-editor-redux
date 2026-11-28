//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_MAP_TILE_DISTANCE_H_
#define RME_MAP_TILE_DISTANCE_H_

#include "map/position.h"

#include <cmath>
#include <cstdlib>
#include <format>
#include <span>
#include <string_view>

// Distance between two tiles as the ruler reports it. Pure: no map, GUI or allocation.
struct TileDistance {
	int dx = 0;
	int dy = 0;
	int dz = 0;
	// Tiles covered by the bounding box of both tiles, both ends included.
	int width = 1;
	int height = 1;
	// Steps with diagonal moves (max of |dx|, |dy|) and without them (|dx| + |dy|).
	int chebyshev = 0;
	int manhattan = 0;
	double euclid = 0.0;
};

[[nodiscard]] inline TileDistance MeasureTiles(const Position& from, const Position& to) noexcept {
	TileDistance distance;
	distance.dx = to.x - from.x;
	distance.dy = to.y - from.y;
	distance.dz = to.z - from.z;
	const int ax = std::abs(distance.dx);
	const int ay = std::abs(distance.dy);
	distance.width = ax + 1;
	distance.height = ay + 1;
	distance.chebyshev = ax > ay ? ax : ay;
	distance.manhattan = ax + ay;
	distance.euclid = std::sqrt(static_cast<double>(ax) * ax + static_cast<double>(ay) * ay);
	return distance;
}

// Writes the ruler label into `buffer` and returns the written part; text that does not fit is
// cut off. The floor difference is shown only when the tiles are on different floors.
// Example: "dx 3  dy -4  |  4 x 5 tiles  |  5.00"
[[nodiscard]] inline std::string_view FormatRulerLabel(const TileDistance& distance, std::span<char> buffer) {
	if (buffer.empty()) {
		return {};
	}
	const auto size = static_cast<std::ptrdiff_t>(buffer.size());
	const auto result = distance.dz != 0
		? std::format_to_n(buffer.data(), size, "dx {}  dy {}  dz {}  |  {} x {} tiles  |  {:.2f}", distance.dx, distance.dy, distance.dz, distance.width, distance.height, distance.euclid)
		: std::format_to_n(buffer.data(), size, "dx {}  dy {}  |  {} x {} tiles  |  {:.2f}", distance.dx, distance.dy, distance.width, distance.height, distance.euclid);
	const auto written = result.size < size ? result.size : size;
	return std::string_view(buffer.data(), static_cast<size_t>(written));
}

#endif
