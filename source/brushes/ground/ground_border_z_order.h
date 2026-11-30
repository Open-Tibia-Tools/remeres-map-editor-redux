//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_BRUSHES_GROUND_GROUND_BORDER_Z_ORDER_H_
#define RME_BRUSHES_GROUND_GROUND_BORDER_Z_ORDER_H_

#include <cstdint>
#include <limits>

class GroundBrush;

// Who borders whom where the painted ground meets another ground (as in BME). Normally the ground
// with the higher z-order lays its outer border over the lower one; these modes override that for
// the brush being painted only. Pure decisions, no map or wx access.
enum class GroundBorderZOrder : uint8_t {
	Off = 0, // the z-order from the brush data decides
	Higher = 1, // the painted ground wins: its outer border goes onto the neighbours
	BorderOnly = 2, // the painted tile only takes the neighbour's outer border; nothing goes onto the neighbour
	Lower = 3, // the painted ground counts as the lowest: every neighbour borders onto it
};

// Persisted encoding of Config::GROUND_BORDER_Z_ORDER (unknown values mean Off).
[[nodiscard]] constexpr GroundBorderZOrder GroundBorderZOrderFromSetting(int value) noexcept {
	switch (value) {
		case 1:
			return GroundBorderZOrder::Higher;
		case 2:
			return GroundBorderZOrder::BorderOnly;
		case 3:
			return GroundBorderZOrder::Lower;
		default:
			return GroundBorderZOrder::Off;
	}
}

[[nodiscard]] constexpr int GroundBorderZOrderToSetting(GroundBorderZOrder mode) noexcept {
	return static_cast<int>(mode);
}

// The mode and the brush it applies to (the one being painted). Passed explicitly to the border
// calculator; a null context or Off keeps the brush data's z-order.
struct GroundBorderZOrderContext {
	const GroundBrush* brush = nullptr;
	GroundBorderZOrder mode = GroundBorderZOrder::Off;
};

// How the border between the tile's ground and one neighbouring ground is found.
enum class GroundBorderZOrderRule : uint8_t {
	Regular, // compare z-orders (EffectiveZOrder) as usual
	NeighbourOuterOnTile, // the neighbour's outer border towards the tile's ground, whatever the z-orders
	None, // no border on this tile from this neighbour
};

// Both grounds are present. `tile_is_painted` / `neighbour_is_painted`: whether that ground is the
// context's brush.
[[nodiscard]] constexpr GroundBorderZOrderRule DecideGroundBorderZOrder(
	GroundBorderZOrder mode, bool tile_is_painted, bool neighbour_is_painted
) noexcept {
	if (tile_is_painted == neighbour_is_painted) {
		return GroundBorderZOrderRule::Regular; // neither (or both): the mode is not about this pair
	}
	switch (mode) {
		case GroundBorderZOrder::Higher:
			// The painted ground wins: its border lies on the other tile, none on its own.
			return neighbour_is_painted ? GroundBorderZOrderRule::NeighbourOuterOnTile : GroundBorderZOrderRule::None;
		case GroundBorderZOrder::BorderOnly:
			// Only the painted tile takes the neighbour's border; the neighbour keeps its own.
			return tile_is_painted ? GroundBorderZOrderRule::NeighbourOuterOnTile : GroundBorderZOrderRule::None;
		case GroundBorderZOrder::Lower:
			// Every neighbour wins: the painted tile takes the neighbour's outer border (never its own
			// inner one towards that neighbour), and nothing goes onto the neighbour.
			return tile_is_painted ? GroundBorderZOrderRule::NeighbourOuterOnTile : GroundBorderZOrderRule::None;
		case GroundBorderZOrder::Off:
			return GroundBorderZOrderRule::Regular;
	}
	return GroundBorderZOrderRule::Regular;
}

// Orders the border clusters on a tile. Wider than a brush z-order (int32), so the painted ground can
// rank strictly above (Higher) or below (Lower) every brush, even one at the int32 limits.
using GroundZOrderKey = int64_t;

// The optional (mountain) border's cluster stays above everything, the painted ground included.
inline constexpr GroundZOrderKey kOptionalBorderZOrderKey = std::numeric_limits<GroundZOrderKey>::max();

// The z-order a ground counts with: the painted ground's is raised above (Higher) or put below
// (Lower) every other; it also orders the border clusters on a tile.
[[nodiscard]] constexpr GroundZOrderKey EffectiveGroundZOrder(GroundBorderZOrder mode, bool is_painted, int32_t z) noexcept {
	if (is_painted && mode == GroundBorderZOrder::Higher) {
		return GroundZOrderKey { std::numeric_limits<int32_t>::max() } + 1;
	}
	if (is_painted && mode == GroundBorderZOrder::Lower) {
		return GroundZOrderKey { std::numeric_limits<int32_t>::min() } - 1;
	}
	return z;
}

#endif
