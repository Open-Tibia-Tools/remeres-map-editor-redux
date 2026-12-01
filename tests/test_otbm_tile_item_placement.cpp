#include "io/otbm/otbm_tile_item_placement.h"

#include <catch2/catch_test_macros.hpp>

using rme::io::otbm::DecideOtbmTileItemPlacement;
using rme::io::otbm::OtbmItemSlot;
using rme::io::otbm::OtbmTileItemAction;

TEST_CASE("OTBM TileAttribute placement places ground variants directly in tile->ground", "[otbm_tile_placement]") {
	// Normal ground or ground_equivalent border (101, 364) in OTBM_ATTR_ITEM
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::TileAttribute, false, false, false, false, 0, 0, true, false, 0)
		== OtbmTileItemAction::PlaceAsGround);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::TileAttribute, false, false, false, false, 0, 0, true, true, 101)
		== OtbmTileItemAction::PlaceAsGround);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::TileAttribute, false, false, false, false, 0, 0, true, true, 0)
		== OtbmTileItemAction::PlaceAsGround);

	// Non-ground item (e.g. MissingItem placeholder) never goes to tile->ground
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::TileAttribute, false, false, false, false, 0, 0, false, false, 0)
		== OtbmTileItemAction::InsertIntoTileItems);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::TileAttribute, true, false, false, false, 101, 0, false, false, 0)
		== OtbmTileItemAction::InsertIntoTileItems);
}

TEST_CASE("OTBM ChildNode placement promotes single ground-equivalent borders and heals legacy duplicates safely", "[otbm_tile_placement]") {
	// Legacy duplicate tile (101 in TileAttribute + equivalent 364 in ChildNode): simple 101 heals cleanly to 364.
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, false, 101, 0, true, true, 101)
		== OtbmTileItemAction::PlaceAsGround);

	// Subsequent equivalent-border children after first promotion (357 with base 101 -> 359 with base 101).
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, false, 357, 101, true, true, 101)
		== OtbmTileItemAction::PlaceAsGround);

	// Do NOT overwrite complex ground (e.g. AID/UID) or invalid ground placeholder when healing duplicate pair.
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, true, false, 101, 0, true, true, 101)
		== OtbmTileItemAction::InsertIntoTileItems);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, true, false, 357, 101, true, true, 101)
		== OtbmTileItemAction::InsertIntoTileItems);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, true, 101, 0, true, true, 101)
		== OtbmTileItemAction::InsertIntoTileItems);

	// Foreign ground (e.g. grass 4526) or non-equivalent border never gets overwritten by child border item.
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, false, 4526, 0, true, true, 101)
		== OtbmTileItemAction::InsertIntoTileItems);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, false, 101, 0, true, true, 0)
		== OtbmTileItemAction::InsertIntoTileItems);

	// Non-ground overlay items (e.g. 3189, 4661) always stay in tile->items.
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, false, 231, 0, false, true, 231)
		== OtbmTileItemAction::InsertIntoTileItems);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, false, false, false, false, 0, 0, false, true, 0)
		== OtbmTileItemAction::InsertIntoTileItems);

	// ChildNode non-ground-equivalent border on empty void tile (e.g. dark wooden floor 3140, optional 371)
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, false, false, false, false, 0, 0, true, true, 0)
		== OtbmTileItemAction::InsertIntoTileItems);
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, false, true, false, false, 0, 0, true, true, 0)
		== OtbmTileItemAction::InsertIntoTileItems);

	// Legacy RME 4.2.0 OTBM storing sole ground_equivalent border (357 with base 101) as OTBM_ITEM child on empty tile
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, false, false, false, false, 0, 0, true, true, 101)
		== OtbmTileItemAction::PlaceAsGround);

	// Second child item on void tile that already has items never promotes to ground
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, false, true, false, false, 0, 0, true, true, 101)
		== OtbmTileItemAction::InsertIntoTileItems);

	// Complex ground item serialized as first child OTBM_ITEM on an empty tile
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, false, false, false, false, 0, 0, true, false, 0)
		== OtbmTileItemAction::PlaceAsGround);

	// Doodad item with ITEM_GROUP_GROUND (e.g. ramp 459) placed over existing ground stays in tile->items
	CHECK(DecideOtbmTileItemPlacement(OtbmItemSlot::ChildNode, true, false, false, false, 101, 0, true, false, 0)
		== OtbmTileItemAction::InsertIntoTileItems);
}
