#include "palette/filters/item_category_rules.h"

#include <catch2/catch_test_macros.hpp>

using namespace PaletteFilters;

TEST_CASE("presets keep their kind of item", "[palette_filters]") {
	const ItemFacts grass { .ground = true, .in_brush = true };
	const ItemFacts border { .border = true };
	const ItemFacts wall { .wall = true, .in_brush = true };
	const ItemFacts wall_door { .wall = true, .door = true, .in_brush = true };
	const ItemFacts table { .table = true, .in_brush = true };
	const ItemFacts carpet { .carpet = true, .in_brush = true };
	const ItemFacts chest { .container = true, .in_doodad_brush = true };

	CHECK(Matches(Category::All, ItemFacts {}));
	CHECK(Matches(Category::Grounds, grass));
	CHECK_FALSE(Matches(Category::Grounds, border));
	CHECK(Matches(Category::Borders, border));
	CHECK(Matches(Category::Walls, wall));
	CHECK_FALSE(Matches(Category::Walls, wall_door));
	CHECK(Matches(Category::Doors, wall_door));
	CHECK(Matches(Category::TablesCarpets, table));
	CHECK(Matches(Category::TablesCarpets, carpet));
	CHECK(Matches(Category::Doodads, chest));
	CHECK(Matches(Category::Containers, chest));
	CHECK_FALSE(Matches(Category::Containers, table));
}

TEST_CASE("unassigned means no brush places the item", "[palette_filters]") {
	CHECK(Matches(Category::Unassigned, ItemFacts {}));
	CHECK(Matches(Category::Unassigned, ItemFacts { .container = true }));
	CHECK_FALSE(Matches(Category::Unassigned, ItemFacts { .ground = true, .in_brush = true }));
	CHECK_FALSE(Matches(Category::Unassigned, ItemFacts { .in_doodad_brush = true }));
	CHECK_FALSE(Matches(Category::Unassigned, ItemFacts { .border = true }));
}

TEST_CASE("preset keys round-trip and unknown keys are rejected", "[palette_filters]") {
	for (const Category category : AllCategories()) {
		CHECK(FromKey(Key(category)) == category);
		CHECK_FALSE(Label(category).empty());
	}
	CHECK(AllCategories().front() == Category::All);
	CHECK_FALSE(FromKey("detected").has_value());
}

TEST_CASE("missing border keeps walkable floors whose ground brush has no border", "[palette_filters]") {
	CHECK(Matches(Category::MissingBorder, ItemFacts { .ground = true, .in_brush = true, .brush_without_border = true }));
	// The brush has a border, the floor has no brush, or it is water / mountain: not listed.
	CHECK_FALSE(Matches(Category::MissingBorder, ItemFacts { .ground = true, .in_brush = true }));
	CHECK_FALSE(Matches(Category::MissingBorder, ItemFacts { .ground = true }));
	CHECK_FALSE(Matches(Category::MissingBorder, ItemFacts { .ground = true, .in_brush = true, .blocking = true, .brush_without_border = true }));
	CHECK_FALSE(Matches(Category::MissingBorder, ItemFacts { .border = true, .brush_without_border = true }));
}
