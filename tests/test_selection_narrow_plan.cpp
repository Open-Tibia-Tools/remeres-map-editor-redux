#include "editor/operations/selection_narrow_plan.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string_view>

using namespace SelectionNarrow;

TEST_CASE("ClassifyItem resolves overlapping traits by priority", "[selection_narrow]") {
	// A brush door is also a wall (IsWall + IsBrushDoor); the door wins.
	REQUIRE(ClassifyItem({ .wall = true, .door = true }) == EntityGroup::Door);
	REQUIRE(ClassifyItem({ .wall = true, .wall_decoration_brush = true, .door = true }) == EntityGroup::Door);

	REQUIRE(ClassifyItem({ .wall = true, .wall_decoration_brush = true }) == EntityGroup::WallDecoration);
	REQUIRE(ClassifyItem({ .hangable = true }) == EntityGroup::WallDecoration);
	REQUIRE(ClassifyItem({ .wall = true }) == EntityGroup::Wall);

	// Client data marks many tables and carpets as clip items, which also report border layer.
	REQUIRE(ClassifyItem({ .border_layer = true, .table = true }) == EntityGroup::Table);
	REQUIRE(ClassifyItem({ .border_layer = true, .carpet = true }) == EntityGroup::Carpet);
	REQUIRE(ClassifyItem({ .border_layer = true }) == EntityGroup::Border);
	REQUIRE(ClassifyItem({ .carpet = true, .table = true }) == EntityGroup::Table);
	REQUIRE(ClassifyItem({ .carpet = true, .doodad_brush = true }) == EntityGroup::Carpet);
	REQUIRE(ClassifyItem({ .doodad_brush = true, .container = true }) == EntityGroup::Doodad);
	REQUIRE(ClassifyItem({ .container = true }) == EntityGroup::Container);
	REQUIRE(ClassifyItem({}) == EntityGroup::OtherItem);
}

TEST_CASE("ClassifyItem keeps ground-slot doodads as doodads", "[selection_narrow]") {
	REQUIRE(ClassifyItem({ .in_ground_slot = true, .has_ground_brush = true }) == EntityGroup::Ground);
	REQUIRE(ClassifyItem({ .in_ground_slot = true }) == EntityGroup::Ground);
	REQUIRE(ClassifyItem({ .in_ground_slot = true, .doodad_brush = true }) == EntityGroup::Doodad);
	// A ground brush wins over a doodad brush on the same ground item.
	REQUIRE(ClassifyItem({ .in_ground_slot = true, .has_ground_brush = true, .doodad_brush = true }) == EntityGroup::Ground);
}

TEST_CASE("KeepsItem keeps the target group and, with BORDER_IS_GROUND, the ground border run", "[selection_narrow]") {
	REQUIRE(KeepsItem(EntityGroup::Wall, EntityGroup::Wall, false, false));
	REQUIRE_FALSE(KeepsItem(EntityGroup::Wall, EntityGroup::Door, false, false));

	REQUIRE(KeepsItem(EntityGroup::Ground, EntityGroup::Border, true, true));
	REQUIRE_FALSE(KeepsItem(EntityGroup::Ground, EntityGroup::Border, true, false));
	REQUIRE_FALSE(KeepsItem(EntityGroup::Ground, EntityGroup::Border, false, true));
	REQUIRE_FALSE(KeepsItem(EntityGroup::Ground, EntityGroup::Wall, true, true));

	// Keep only Borders keeps borders whatever the setting.
	REQUIRE(KeepsItem(EntityGroup::Border, EntityGroup::Border, true, true));
	REQUIRE(KeepsItem(EntityGroup::Border, EntityGroup::Border, false, false));
}

TEST_CASE("every entity group has a distinct menu label", "[selection_narrow]") {
	std::set<std::string_view> labels;
	for (const EntityGroup group : kEntityGroups) {
		const std::string_view label = EntityGroupLabel(group);
		REQUIRE_FALSE(label.empty());
		labels.insert(label);
	}
	REQUIRE(labels.size() == kEntityGroups.size());
}
