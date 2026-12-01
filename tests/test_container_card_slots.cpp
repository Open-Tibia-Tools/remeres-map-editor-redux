// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "ui/search/container_card_slots.h"

using rme::ui::search::ContainerSlot;
using rme::ui::search::ContainerSlotAt;
using rme::ui::search::ContainerSlotStrip;

namespace {
	// Container at (10, 20); its row of items starts at (50, 6), 32 px slots 36 apart.
	ContainerSlotStrip Strip(size_t items, int right_limit = 1000) {
		return ContainerSlotStrip { 10, 20, 50, 6, 32, 36, right_limit, items };
	}
}

TEST_CASE("every item shows when the card is wide enough", "[container_card_slots]") {
	CHECK(Strip(5).VisibleItems() == 5);
	CHECK(Strip(0).VisibleItems() == 0);
}

TEST_CASE("a narrow card shows the items that fit, the rest go to the badge", "[container_card_slots]") {
	// Slots end at 82, 118, 154, 190: a limit of 154 fits three.
	CHECK(Strip(5, 154).VisibleItems() == 3);
	CHECK(Strip(5, 153).VisibleItems() == 2);
	CHECK(Strip(5, 81).VisibleItems() == 0);
}

// CodeRabbit on #1183: the whole container card animated as one target; each
// slot under the pointer must be told apart so only its item animates.
TEST_CASE("the pointer picks the container or one item of the row", "[container_card_slots]") {
	const auto strip = Strip(3);
	CHECK(ContainerSlotAt(strip, 10, 20) == ContainerSlot { ContainerSlot::Kind::Container, 0 });
	CHECK(ContainerSlotAt(strip, 41, 51) == ContainerSlot { ContainerSlot::Kind::Container, 0 });
	CHECK(ContainerSlotAt(strip, 50, 6).IsItem(0));
	CHECK(ContainerSlotAt(strip, 86, 37).IsItem(1));
	CHECK(ContainerSlotAt(strip, 122, 10).IsItem(2));
}

TEST_CASE("gaps, edges, hidden items and empty space hit no slot", "[container_card_slots]") {
	const auto strip = Strip(3);
	// The 4 px gap between the first and the second item.
	CHECK(ContainerSlotAt(strip, 83, 10).kind == ContainerSlot::Kind::None);
	// One past the right and bottom edges of the container.
	CHECK(ContainerSlotAt(strip, 42, 30).kind == ContainerSlot::Kind::None);
	CHECK(ContainerSlotAt(strip, 20, 52).kind == ContainerSlot::Kind::None);
	// Where a fourth item would be.
	CHECK(ContainerSlotAt(strip, 160, 10).kind == ContainerSlot::Kind::None);
	// An item cut by the "+N" badge is not hovered.
	CHECK(ContainerSlotAt(Strip(3, 118), 122, 10).kind == ContainerSlot::Kind::None);
}
