// Ground border z-order modes (as in BME): which ground borders which where the painted ground
// meets another, and the z-order each ground counts with. Pure decisions, no map or wx.
#include "brushes/ground/ground_border_z_order.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>

namespace {

	using Mode = GroundBorderZOrder;
	using Rule = GroundBorderZOrderRule;

} // namespace

TEST_CASE("the setting round-trips and unknown values mean off", "[ground_border_z_order]") {
	for (const Mode mode : { Mode::Off, Mode::Higher, Mode::BorderOnly, Mode::Lower }) {
		CHECK(GroundBorderZOrderFromSetting(GroundBorderZOrderToSetting(mode)) == mode);
	}
	CHECK(GroundBorderZOrderFromSetting(-1) == Mode::Off);
	CHECK(GroundBorderZOrderFromSetting(7) == Mode::Off);
}

TEST_CASE("pairs without the painted ground follow the brush data", "[ground_border_z_order]") {
	for (const Mode mode : { Mode::Off, Mode::Higher, Mode::BorderOnly, Mode::Lower }) {
		CHECK(DecideGroundBorderZOrder(mode, false, false) == Rule::Regular);
		CHECK(DecideGroundBorderZOrder(mode, true, true) == Rule::Regular); // same ground: no border between them
		CHECK(EffectiveGroundZOrder(mode, false, 1234) == 1234);
	}
	CHECK(DecideGroundBorderZOrder(Mode::Off, true, false) == Rule::Regular);
	CHECK(DecideGroundBorderZOrder(Mode::Off, false, true) == Rule::Regular);
	CHECK(EffectiveGroundZOrder(Mode::Off, true, 1234) == 1234);
}

TEST_CASE("higher: the painted ground borders its neighbours, never the other way", "[ground_border_z_order]") {
	// On a neighbour's tile, the painted ground's outer border; on the painted tile, nothing.
	CHECK(DecideGroundBorderZOrder(Mode::Higher, false, true) == Rule::NeighbourOuterOnTile);
	CHECK(DecideGroundBorderZOrder(Mode::Higher, true, false) == Rule::None);
	// Its clusters stack above every other ground's, below the optional (mountain) border.
	CHECK(EffectiveGroundZOrder(Mode::Higher, true, 10) > EffectiveGroundZOrder(Mode::Higher, false, 1'000'000));
	CHECK(EffectiveGroundZOrder(Mode::Higher, true, 10) < kOptionalBorderZOrderKey);
}

TEST_CASE("higher and lower stay strict at the int32 z-order limits", "[ground_border_z_order]") {
	// Brush data may use any int32 z-order; the painted ground must neither tie with nor be outranked
	// by a neighbour at the extremes (fixed int32 sentinels did both).
	constexpr int32_t kMax = std::numeric_limits<int32_t>::max();
	constexpr int32_t kMin = std::numeric_limits<int32_t>::min();
	for (const int32_t painted : { kMin, -1, 0, kMax }) {
		for (const int32_t neighbour : { kMin, kMin + 1, 0, kMax - 1, kMax }) {
			CHECK(EffectiveGroundZOrder(Mode::Higher, true, painted) > EffectiveGroundZOrder(Mode::Higher, false, neighbour));
			CHECK(EffectiveGroundZOrder(Mode::Lower, true, painted) < EffectiveGroundZOrder(Mode::Lower, false, neighbour));
		}
	}
	CHECK(EffectiveGroundZOrder(Mode::Higher, true, kMax) < kOptionalBorderZOrderKey);
}

TEST_CASE("border only: just the painted tile takes the neighbour's border", "[ground_border_z_order]") {
	CHECK(DecideGroundBorderZOrder(Mode::BorderOnly, true, false) == Rule::NeighbourOuterOnTile);
	CHECK(DecideGroundBorderZOrder(Mode::BorderOnly, false, true) == Rule::None);
	CHECK(EffectiveGroundZOrder(Mode::BorderOnly, true, 10) == 10);
}

TEST_CASE("lower: every neighbour borders onto the painted ground", "[ground_border_z_order]") {
	// On the painted tile, the neighbour's outer border (not the painted ground's own inner border, which
	// the regular z-order path would pick); on the neighbour's tile, nothing from the painted ground.
	CHECK(DecideGroundBorderZOrder(Mode::Lower, true, false) == Rule::NeighbourOuterOnTile);
	CHECK(DecideGroundBorderZOrder(Mode::Lower, false, true) == Rule::None);
	const int32_t almost_lowest = std::numeric_limits<int32_t>::min() + 2;
	CHECK(EffectiveGroundZOrder(Mode::Lower, true, 1'000'000) < EffectiveGroundZOrder(Mode::Lower, false, almost_lowest));
}
