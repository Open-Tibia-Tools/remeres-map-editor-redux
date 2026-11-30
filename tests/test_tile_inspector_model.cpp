#include "ui/tile_properties/tile_inspector_model.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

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
	CHECK_FALSE(RowActionSlot(RowAction::None).has_value());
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

TEST_CASE("map flags over several tiles", "[tile_inspector]") {
	CHECK(FlagStateOf(0, 10) == FlagState::Off);
	CHECK(FlagStateOf(10, 10) == FlagState::On);
	CHECK(FlagStateOf(3, 10) == FlagState::Mixed);
	CHECK(FlagStateOf(0, 0) == FlagState::Off);
	CHECK(FlagLabel("No PvP", 3, 10, true) == "No PvP 3/10");
	CHECK(FlagLabel("No PvP", 3, 10, false) == "No PvP");
}

TEST_CASE("common value of several targets", "[tile_inspector]") {
	const std::array<long, 3> same { 1000, 1000, 1000 };
	const std::array<long, 3> mixed { 1000, 0, 1000 };
	CHECK(CommonValue(same) == 1000);
	CHECK_FALSE(CommonValue(mixed).has_value());
	CHECK_FALSE(CommonValue(std::span<const long> {}).has_value());
}

TEST_CASE("grouping keeps first-seen order among equal sizes, largest first", "[tile_inspector]") {
	const std::array<uint32_t, 7> keys { 5, 7, 5, 9, 7, 5, 4 };
	const auto groups = GroupByKey(keys);
	REQUIRE(groups.size() == 4);
	CHECK(groups[0] == std::vector<std::size_t> { 0, 2, 5 }); // 5 x3
	CHECK(groups[1] == std::vector<std::size_t> { 1, 4 }); // 7 x2
	CHECK(groups[2] == std::vector<std::size_t> { 3 }); // 9 first seen before 4
	CHECK(groups[3] == std::vector<std::size_t> { 6 });
	CHECK(GroupByKey(std::span<const uint32_t> {}).empty());
}

TEST_CASE("aggregate limits and caption", "[tile_inspector]") {
	CHECK(CanAggregate(kMaxAggregateTiles));
	CHECK_FALSE(CanAggregate(kMaxAggregateTiles + 1));
	CHECK(SelectionSummary(12, 40, 7) == "Selection: 12 tiles, 40 items, 7 kinds");
	CHECK(SelectionSummary(6, 12, 1) == "Selection: 6 tiles, 12 items, 1 kind");
	CHECK(SelectionSummary(1, 1, 1) == "Selection: 1 tile, 1 item, 1 kind");
}

TEST_CASE("count limit depends on the item", "[tile_inspector]") {
	CHECK(MaxCount({}) == 7);
	CHECK(MaxCount({ .stackable = true }) == 100);
	CHECK(MaxCount({ .charged = true }) == 7);
	CHECK(MaxCount({ .charged = true, .client_charged = true }) == 250);
	CHECK(MaxCount({ .stackable = true, .extra_charged = true }) == 65500);
}
