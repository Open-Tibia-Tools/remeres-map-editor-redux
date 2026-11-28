#include "ui/tile_properties/tile_inspector_model.h"

#include <catch2/catch_test_macros.hpp>

using namespace TileInspector;

TEST_CASE("row kind follows the first matching item kind", "[tile_inspector]") {
	CHECK(KindLabel({}) == "item");
	CHECK(KindLabel({ .ground = true }) == "ground");
	CHECK(KindLabel({ .border = true }) == "border");
	CHECK(KindLabel({ .stackable = true }) == "stack");
	CHECK(KindLabel({ .door = true, .text = true }) == "door");
	CHECK(KindLabel({ .container = true, .stackable = true }) == "container");
	CHECK(KindLabel({ .fluid = true, .ground = true }) == "fluid");
}

TEST_CASE("row subtitle and count badge", "[tile_inspector]") {
	CHECK(RowSubtitle(2160, "stack") == "id 2160 \xC2\xB7 stack");
	CHECK(RowSubtitle(0, "item") == "item");
	CHECK(CountLabel(true, 25) == "\xC3\x97" "25");
	CHECK(CountLabel(true, 1).empty());
	CHECK(CountLabel(false, 25).empty());
}

TEST_CASE("contents filter matches names and id prefixes", "[tile_inspector]") {
	CHECK(MatchesFilter("", 2160, "crystal coin"));
	CHECK(MatchesFilter("   ", 2160, "crystal coin"));
	CHECK(MatchesFilter("COIN", 2160, "crystal coin"));
	CHECK(MatchesFilter(" stal ", 2160, "crystal coin"));
	CHECK(MatchesFilter("216", 2160, "crystal coin"));
	CHECK_FALSE(MatchesFilter("160", 2160, "crystal coin")); // ids match from the start only
	CHECK_FALSE(MatchesFilter("torch", 2160, "crystal coin"));
}

TEST_CASE("inline row actions sit right to left: delete, up, down", "[tile_inspector]") {
	CHECK(RowActionAt(0, 22) == RowAction::Delete);
	CHECK(RowActionAt(21, 22) == RowAction::Delete);
	CHECK(RowActionAt(22, 22) == RowAction::MoveUp);
	CHECK(RowActionAt(43, 22) == RowAction::MoveUp);
	CHECK(RowActionAt(44, 22) == RowAction::MoveDown);
	CHECK(RowActionAt(65, 22) == RowAction::MoveDown);
	CHECK(RowActionAt(66, 22) == RowAction::None);
	CHECK(RowActionAt(-1, 22) == RowAction::None);
	CHECK(RowActionAt(5, 0) == RowAction::None);
	CHECK(RowActionSlot(RowAction::MoveDown) == 2);
	CHECK(RowActionSlot(RowAction::None) == -1);
}

TEST_CASE("action and unique ids follow the server ranges", "[tile_inspector]") {
	CHECK_FALSE(ActionIdError(0));
	CHECK(ActionIdError(1));
	CHECK(ActionIdError(99));
	CHECK_FALSE(ActionIdError(100));
	CHECK_FALSE(ActionIdError(65535));
	CHECK(ActionIdError(65536));

	CHECK_FALSE(UniqueIdError(0));
	CHECK(UniqueIdError(999));
	CHECK_FALSE(UniqueIdError(1000));
	CHECK(UniqueIdError(-5));

	CHECK_FALSE(TierError(0));
	CHECK_FALSE(TierError(255));
	CHECK(TierError(256));
}

TEST_CASE("count limit depends on the item", "[tile_inspector]") {
	CHECK(MaxCount({}) == 7);
	CHECK(MaxCount({ .stackable = true }) == 100);
	CHECK(MaxCount({ .charged = true }) == 7);
	CHECK(MaxCount({ .charged = true, .client_charged = true }) == 250);
	CHECK(MaxCount({ .stackable = true, .extra_charged = true }) == 65500);
}
