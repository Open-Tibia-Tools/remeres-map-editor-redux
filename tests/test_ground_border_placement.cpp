#include "brushes/ground/ground_border_placement.h"

#include <catch2/catch_test_macros.hpp>

using rme::brushes::ground::BorderPlacementAction;
using rme::brushes::ground::DecideBorderGroundReset;
using rme::brushes::ground::DecideBorderItemPlacement;

TEST_CASE("DecideBorderGroundReset reverts valid border-variant ground back to base ground", "[ground_border_placement]") {
	CHECK(DecideBorderGroundReset(false, false, 101) == std::nullopt);
	CHECK(DecideBorderGroundReset(true, true, 101) == std::nullopt);
	CHECK(DecideBorderGroundReset(true, false, 0) == std::nullopt);
	CHECK(DecideBorderGroundReset(true, false, 101) == 101);
	CHECK(DecideBorderGroundReset(true, false, 231) == 231);
}

TEST_CASE("DecideBorderItemPlacement replaces ground only for matching ground-equivalent variants", "[ground_border_placement]") {
	// Void or invalid ground must never be replaced by a border item.
	CHECK(DecideBorderItemPlacement(false, false, 0, 0, true, 101) == BorderPlacementAction::InsertIntoTileItems);
	CHECK(DecideBorderItemPlacement(true, true, 101, 0, true, 101) == BorderPlacementAction::InsertIntoTileItems);

	// Base ground (101) receives its ground-equivalent border (364 -> base 101) directly in tile->ground.
	CHECK(DecideBorderItemPlacement(true, false, 101, 0, true, 101) == BorderPlacementAction::ReplaceTileGround);

	// Sequential multi-direction borders (e.g. N=357 followed by E=358 on 101) keep replacing tile->ground.
	CHECK(DecideBorderItemPlacement(true, false, 357, 101, true, 101) == BorderPlacementAction::ReplaceTileGround);

	// Non-ground transparent overlay (e.g. 3189, 4661) stays in tile->items even if border_base_ground_id != 0.
	CHECK(DecideBorderItemPlacement(true, false, 4634, 231, false, 0) == BorderPlacementAction::InsertIntoTileItems);
	CHECK(DecideBorderItemPlacement(true, false, 3152, 0, false, 3152) == BorderPlacementAction::InsertIntoTileItems);

	// Foreign ground (e.g. grass 4526) or standalone optional border (371, base 0) stays in tile->items.
	CHECK(DecideBorderItemPlacement(true, false, 4526, 0, true, 101) == BorderPlacementAction::InsertIntoTileItems);
	CHECK(DecideBorderItemPlacement(true, false, 101, 0, true, 0) == BorderPlacementAction::InsertIntoTileItems);
}
