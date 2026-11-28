#include "palette/controls/palette_tooltip_model.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace PaletteTooltip;
using Clock = HoverDelay::Clock;

TEST_CASE("every item says walkable or unpassable and moveable or unmovable", "[palette_tooltip]") {
	const auto plain = DescribeFlags({});
	REQUIRE(plain.size() == 2);
	CHECK(plain[0] == "Walkable");
	CHECK(plain[1] == "Unmovable");

	const auto wall = DescribeFlags({ .unpassable = true, .block_missiles = true, .hook_south = true });
	CHECK(wall == std::vector<std::string_view> { "Unpassable", "Unmovable", "Blocks missiles", "Hook south" });

	const auto coin = DescribeFlags({ .moveable = true, .pickupable = true, .stackable = true });
	CHECK(coin == std::vector<std::string_view> { "Walkable", "Moveable", "Pickupable", "Stackable" });
}

TEST_CASE("a RAW item tooltip lists its id, flags and decay", "[palette_tooltip]") {
	const std::array<uint32_t, 1> ids { 2148 };
	const std::array<ItemFlagFacts, 1> items { ItemFlagFacts { .moveable = true, .pickupable = true, .stackable = true, .decays = true } };
	CHECK(Build({ .name = "gold coin", .kind = "RAW", .item_ids = ids, .items = items }) == "gold coin\nType: RAW\nID: 2148\nFlags: Walkable, Moveable, Pickupable, Stackable\nDecays");
}

TEST_CASE("a multi-item brush lists each flag once and counts decaying items", "[palette_tooltip]") {
	const std::array<uint32_t, 3> ids { 100, 101, 102 };
	const std::array<ItemFlagFacts, 3> items {
		ItemFlagFacts { .unpassable = true },
		ItemFlagFacts { .unpassable = true, .decays = true },
		ItemFlagFacts { .has_elevation = true },
	};
	CHECK(Build({ .name = "rocks", .kind = "Doodad", .item_ids = ids, .items = items }) == "rocks\nType: Doodad\nIDs: 100, 101, 102\nFlags: Unpassable, Unmovable, Walkable, Has elevation\nDecays: 1 of 3 items");
}

TEST_CASE("long id and flag lists end with +N more", "[palette_tooltip]") {
	const std::array<uint32_t, 5> ids { 1, 2, 3, 4, 5 };
	const std::array<ItemFlagFacts, 1> items { ItemFlagFacts { .moveable = true, .pickupable = true, .stackable = true } };
	const std::string text = Build({ .name = "pile", .kind = "", .item_ids = ids, .items = items }, Limits { .ids = 3, .flags = 2 });
	CHECK(text == "pile\nIDs: 1, 2, 3, +2 more\nFlags: Walkable, Moveable, +2 more");
}

TEST_CASE("a brush without items shows only its name and kind", "[palette_tooltip]") {
	CHECK(Build({ .name = "spawn", .kind = "Spawn" }) == "spawn\nType: Spawn");
}

TEST_CASE("the tooltip is due only after resting kDelay on one cell", "[palette_tooltip]") {
	HoverDelay delay;
	const Clock::time_point t0 = Clock::now();
	CHECK_FALSE(delay.Due(t0));

	CHECK(delay.Hover(4, t0));
	CHECK_FALSE(delay.Hover(4, t0 + kDelay / 2)); // same cell: the wait continues
	CHECK_FALSE(delay.Due(t0 + kDelay - std::chrono::milliseconds(1)));
	REQUIRE(delay.Due(t0 + kDelay));
	CHECK(*delay.Due(t0 + kDelay) == 4);

	delay.MarkShown();
	CHECK_FALSE(delay.Due(t0 + std::chrono::seconds(10))); // once per hover
}

TEST_CASE("an early timer tick knows how long is left", "[palette_tooltip]") {
	HoverDelay delay;
	const Clock::time_point t0 = Clock::now();
	CHECK(delay.Remaining(t0) == std::chrono::milliseconds::zero());
	delay.Hover(3, t0);
	CHECK(delay.Remaining(t0 + kDelay - std::chrono::milliseconds(10)) == std::chrono::milliseconds(10));
	CHECK(delay.Remaining(t0 + kDelay) == std::chrono::milliseconds::zero());
	delay.MarkShown();
	CHECK(delay.Remaining(t0 + std::chrono::milliseconds(100)) == std::chrono::milliseconds::zero());
}

TEST_CASE("moving to another cell or leaving restarts the wait", "[palette_tooltip]") {
	HoverDelay delay;
	const Clock::time_point t0 = Clock::now();
	const Clock::time_point moved = t0 + kDelay * 3 / 4;
	delay.Hover(1, t0);
	CHECK(delay.Hover(2, moved));
	CHECK_FALSE(delay.Due(t0 + kDelay)); // due for cell 1, but cell 2 started later
	REQUIRE(delay.Due(moved + kDelay));
	CHECK(*delay.Due(moved + kDelay) == 2);

	// Leaving the grid (-1) from a cell cancels its wait.
	CHECK(delay.Hover(-1, moved + kDelay / 2));
	CHECK_FALSE(delay.Due(moved + kDelay * 3));

	delay.Reset();
	CHECK(delay.HoveredIndex() == -1);
	CHECK_FALSE(delay.Due(t0 + std::chrono::seconds(10)));

	// Off the grid (-1) never shows anything.
	delay.Hover(-1, t0);
	CHECK_FALSE(delay.Due(t0 + std::chrono::seconds(10)));
}

TEST_CASE("a new cell can show its tip after the previous one was shown", "[palette_tooltip]") {
	HoverDelay delay;
	const Clock::time_point t0 = Clock::now();
	delay.Hover(1, t0);
	delay.MarkShown();
	CHECK(delay.Hover(5, t0 + kDelay));
	REQUIRE(delay.Due(t0 + kDelay * 2));
	CHECK(*delay.Due(t0 + kDelay * 2) == 5);
}
