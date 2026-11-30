#include "palette/controls/brush_tooltip_model.h"
#include "ui/controls/hover_delay.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace PaletteTooltip;
using rme::ui::tooltip::HoverDelay;
using rme::ui::tooltip::kDefaultHoverDelay;
using Clock = HoverDelay::Clock;

namespace {
	float FixedMeasure(std::string_view text, float font_size) {
		return static_cast<float>(text.size()) * (font_size * 0.55f);
	}
} // namespace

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

TEST_CASE("RAW and creature brushes produce compact 1-column cards", "[palette_tooltip]") {
	BrushFactsInput raw;
	raw.name = "gold coin";
	raw.kind = "RAW";
	raw.primary_item_id = 2148;
	raw.variant_ids = { 2148 };
	raw.flag_items = { ItemFlagFacts { .moveable = true, .pickupable = true, .stackable = true, .decays = true } };

	const CardData raw_card = BuildBrushCardData(raw);
	CHECK_FALSE(raw_card.two_column);
	CHECK(raw_card.title == "gold coin");
	CHECK(raw_card.subtitle == "RAW  |  #2148");
	CHECK(raw_card.header_item_id == 2148);
	CHECK(raw_card.decay_text == "Decays");
	CHECK(raw_card.variant_slots.empty());
	CHECK(raw_card.spatial_grids.empty());

	BrushFactsInput spawn;
	spawn.name = "Spawn";
	spawn.kind = "Spawn";
	const CardData spawn_card = BuildBrushCardData(spawn);
	CHECK_FALSE(spawn_card.two_column);
	CHECK(spawn_card.subtitle == "Spawn");
	CHECK(spawn_card.flags.empty());
}

TEST_CASE("ground brush auto-detects 2-column card with variants and 3x3 autoborder", "[palette_tooltip]") {
	BrushFactsInput ground;
	ground.name = "grass";
	ground.kind = "Ground";
	ground.accent = CardAccent::Ground;
	ground.primary_item_id = 4526;
	ground.variant_ids = { 4526, 4527, 4528 };
	ground.flag_items = { ItemFlagFacts {}, ItemFlagFacts {}, ItemFlagFacts {} };
	ground.extra_border_count = 3;

	std::array<uint32_t, 13> border {};
	border[1] = 4542; // N
	border[2] = 4543; // E
	border[3] = 4544; // S
	border[4] = 4545; // W
	border[5] = 4546; // NW
	border[6] = 4547; // NE
	border[7] = 4548; // SW
	border[8] = 4549; // SE
	border[9] = 4550; // CNW
	ground.default_autoborder = border;

	const CardData card = BuildBrushCardData(ground);
	REQUIRE(card.two_column);
	CHECK(card.variants_title == "Ground Variants");
	CHECK(card.variant_cols == 4);
	REQUIRE(card.variant_slots.size() == 4);
	CHECK(card.variant_slots[0].item_id == 4526);
	CHECK(card.variant_slots[1].item_id == 4527);
	CHECK(card.variant_slots[2].item_id == 4528);
	CHECK(card.variant_slots[3].render_empty_slot);
	CHECK(card.variant_slots[3].overflow_count == 0);
	CHECK_FALSE(card.variant_slots[3].IsEmpty());

	REQUIRE(card.spatial_grids.size() == 2);
	const SpatialGrid& outer = card.spatial_grids[0];
	CHECK(outer.title == "Default Autoborder");
	CHECK(outer.cols == 3);
	CHECK(outer.rows == 3);
	REQUIRE(outer.slots.size() == 9);
	CHECK(outer.slots[0].item_id == 4550);
	CHECK(outer.slots[0].tag == "NW");
	CHECK(outer.slots[1].item_id == 4542);
	CHECK(outer.slots[1].tag == "N");
	CHECK(outer.slots[4].item_id == 4526);
	CHECK(outer.slots[4].tag == "Base");

	const SpatialGrid& corners = card.spatial_grids[1];
	CHECK(corners.title == "Corners");
	CHECK(corners.dock_right_of_previous);
	CHECK(corners.cols == 1);
	REQUIRE(corners.slots.size() == 4);
	CHECK(corners.slots[0].item_id == 4546);
	CHECK(corners.slots[0].tag == "CNW");
	CHECK(corners.slots[0].tag_anchor == TagAnchor::BottomRight);
	CHECK(corners.slots[1].item_id == 4547);
	CHECK(corners.slots[1].tag == "CNE");
	CHECK(corners.slots[1].tag_anchor == TagAnchor::BottomLeft);
	CHECK(corners.slots[2].item_id == 4548);
	CHECK(corners.slots[2].tag == "CSW");
	CHECK(corners.slots[2].tag_anchor == TagAnchor::TopRight);
	CHECK(corners.slots[3].item_id == 4549);
	CHECK(corners.slots[3].tag == "CSE");
	CHECK(corners.slots[3].tag_anchor == TagAnchor::TopLeft);

	// Ground brush with >3 variants places overflow count in 4th slot (e.g., 54 -> 3 + 51+).
	BrushFactsInput large_ground = ground;
	large_ground.variant_ids.clear();
	for (uint32_t i = 0; i < 54; ++i) {
		large_ground.variant_ids.push_back(4500 + i);
	}
	const CardData large_card = BuildBrushCardData(large_ground);
	REQUIRE(large_card.variant_slots.size() == 4);
	CHECK(large_card.variant_slots[0].item_id == 4500);
	CHECK(large_card.variant_slots[2].item_id == 4502);
	CHECK(large_card.variant_slots[3].overflow_count == 51);
}

TEST_CASE("wall, carpet, and table brushes auto-detect directional layouts", "[palette_tooltip]") {
	BrushFactsInput wall;
	wall.name = "stone wall";
	wall.kind = "Wall";
	wall.primary_item_id = 1025;
	wall.wall_alignments[6] = 1025; // H
	wall.wall_alignments[9] = 1026; // V
	wall.wall_alignments[0] = 1027; // Pole
	wall.wall_doors = { 1212, 1213 };
	const CardData wall_card = BuildBrushCardData(wall);
	REQUIRE(wall_card.two_column);
	REQUIRE(wall_card.spatial_grids.size() == 2);
	CHECK(wall_card.spatial_grids[0].title == "Wall Pieces");
	CHECK(wall_card.spatial_grids[0].slots[0].tag == "H");
	CHECK(wall_card.spatial_grids[0].slots[1].tag == "V");
	CHECK(wall_card.spatial_grids[0].slots[2].tag == "Pole");
	CHECK(wall_card.spatial_grids[1].title == "Doors");
	REQUIRE(wall_card.spatial_grids[1].slots.size() == 2);

	BrushFactsInput carpet;
	carpet.name = "red carpet";
	carpet.kind = "Carpet";
	carpet.carpet_alignments[1] = 2001;  // N
	carpet.carpet_alignments[5] = 2002;  // CNW only (no dnw..dse)
	carpet.carpet_alignments[6] = 2003;  // CNE
	carpet.carpet_alignments[7] = 2004;  // CSW
	carpet.carpet_alignments[8] = 2005;  // CSE
	carpet.carpet_alignments[13] = 2000; // Ctr
	const CardData carpet_card = BuildBrushCardData(carpet);
	REQUIRE(carpet_card.two_column);
	REQUIRE(carpet_card.spatial_grids.size() == 2);
	CHECK(carpet_card.spatial_grids[0].title == "Carpet Layout");
	CHECK(carpet_card.spatial_grids[0].slots[0].item_id == 2002);
	CHECK(carpet_card.spatial_grids[0].slots[0].tag == "CNW");
	CHECK(carpet_card.spatial_grids[0].slots[0].tag_anchor == TagAnchor::BottomRight);
	CHECK(carpet_card.spatial_grids[0].slots[1].item_id == 2001);
	CHECK(carpet_card.spatial_grids[0].slots[2].item_id == 2003);
	CHECK(carpet_card.spatial_grids[0].slots[2].tag == "CNE");
	CHECK(carpet_card.spatial_grids[0].slots[4].item_id == 2000);
	CHECK(carpet_card.spatial_grids[0].slots[4].tag == "Ctr");
	CHECK(carpet_card.spatial_grids[0].slots[6].item_id == 2004);
	CHECK(carpet_card.spatial_grids[0].slots[8].item_id == 2005);
	// Docked Corners column displays 4 empty slots when only one corner set exists.
	const SpatialGrid& carpet_corners = carpet_card.spatial_grids[1];
	CHECK(carpet_corners.title == "Corners");
	CHECK(carpet_corners.dock_right_of_previous);
	REQUIRE(carpet_corners.slots.size() == 4);
	for (const TileSlot& slot : carpet_corners.slots) {
		CHECK(slot.item_id == 0);
		CHECK(slot.render_empty_slot);
		CHECK_FALSE(slot.IsEmpty());
	}

	BrushFactsInput table;
	table.name = "oak table";
	table.kind = "Table";
	table.table_alignments[0] = 3001; // N
	table.table_alignments[4] = 3002; // H
	table.table_alignments[6] = 3003; // Alone
	const CardData table_card = BuildBrushCardData(table);
	REQUIRE(table_card.two_column);
	REQUIRE(table_card.spatial_grids.size() == 2);
	CHECK(table_card.spatial_grids[0].title == "Table Layout");
	CHECK(table_card.spatial_grids[0].slots[1].item_id == 3001);
	CHECK(table_card.spatial_grids[0].slots[4].item_id == 3002);
	CHECK(table_card.spatial_grids[1].title == "Vertical & Alone");
	CHECK(table_card.spatial_grids[1].slots[0].item_id == 3003);
}

TEST_CASE("doodad variant grid uses power-of-2 widths (2, 4, 8) with empty padding and +N overflow", "[palette_tooltip]") {
	BrushFactsInput doodad;
	doodad.name = "trees";
	doodad.kind = "Doodad";
	doodad.primary_item_id = 5001;

	// 1–2 items -> width 2
	doodad.variant_ids = { 5001, 5002 };
	auto card2 = BuildBrushCardData(doodad);
	CHECK(card2.variant_cols == 2);
	CHECK(card2.variant_slots.size() == 2);

	// 3–4 items -> width 4 (3 items pads 4th slot empty)
	doodad.variant_ids = { 5001, 5002, 5003 };
	auto card3 = BuildBrushCardData(doodad);
	CHECK(card3.variant_cols == 4);
	REQUIRE(card3.variant_slots.size() == 4);
	CHECK(card3.variant_slots[3].render_empty_slot);

	// 5–6 items -> width 6 (5 items pads 6th slot empty)
	doodad.variant_ids = { 5001, 5002, 5003, 5004, 5005 };
	auto card5 = BuildBrushCardData(doodad);
	CHECK(card5.variant_cols == 6);
	REQUIRE(card5.variant_slots.size() == 6);
	CHECK(card5.variant_slots[4].item_id == 5005);
	CHECK(card5.variant_slots[5].render_empty_slot);

	doodad.variant_ids = { 5001, 5002, 5003, 5004, 5005, 5006 };
	auto card6 = BuildBrushCardData(doodad);
	CHECK(card6.variant_cols == 6);
	REQUIRE(card6.variant_slots.size() == 6);
	CHECK(card6.variant_slots[5].item_id == 5006);

	// 7 items -> width 8, 8th slot empty
	doodad.variant_ids = { 5001, 5002, 5003, 5004, 5005, 5006, 5007 };
	auto card7 = BuildBrushCardData(doodad);
	CHECK(card7.variant_cols == 8);
	REQUIRE(card7.variant_slots.size() == 8);
	CHECK(card7.variant_slots[6].item_id == 5007);
	CHECK(card7.variant_slots[7].item_id == 0);
	CHECK(card7.variant_slots[7].render_empty_slot);

	// 15 items -> width 8 (2 rows = 16 slots, 16th slot empty)
	doodad.variant_ids.clear();
	for (uint32_t i = 1; i <= 15; ++i) {
		doodad.variant_ids.push_back(5000 + i);
	}
	const CardData card15 = BuildBrushCardData(doodad);
	REQUIRE(card15.two_column);
	CHECK(card15.variant_cols == 8);
	REQUIRE(card15.variant_slots.size() == 16);
	CHECK(card15.variant_slots[14].item_id == 5015);
	CHECK(card15.variant_slots[15].render_empty_slot);

	// 20 items -> capped at 2x8 with N+ overflow in slot 16
	for (uint32_t i = 16; i <= 20; ++i) {
		doodad.variant_ids.push_back(5000 + i);
	}
	const CardData card20 = BuildBrushCardData(doodad);
	CHECK(card20.variant_cols == 8);
	REQUIRE(card20.variant_slots.size() == 16);
	CHECK(card20.variant_slots[14].item_id == 5015);
	CHECK(card20.variant_slots[15].overflow_count == 5);
}

TEST_CASE("doodad alternate composites pack compactly without Alt labels and fuse tiles seamlessly", "[palette_tooltip]") {
	// Ancient fountain XML has column-major (0,0), (0,1), (1,0), (1,1) order across 2 alternates.
	BrushFactsInput fountain;
	fountain.name = "ancient fountain - on";
	fountain.kind = "Doodad";
	fountain.primary_item_id = 3729;
	fountain.variant_ids = { 3733, 3735, 3734, 3736, 3729, 3731, 3730, 3732 };
	fountain.doodad_composites = {
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 3733 },
				CompositeCell { .x = 0, .y = 1, .item_id = 3735 },
				CompositeCell { .x = 1, .y = 0, .item_id = 3734 },
				CompositeCell { .x = 1, .y = 1, .item_id = 3736 },
			},
		},
		DoodadCompositeInput {
			.alternative_index = 1,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 3729 },
				CompositeCell { .x = 0, .y = 1, .item_id = 3731 },
				CompositeCell { .x = 1, .y = 0, .item_id = 3730 },
				CompositeCell { .x = 1, .y = 1, .item_id = 3732 },
			},
		},
	};

	const CardData card = BuildBrushCardData(fountain);
	REQUIRE(card.two_column);
	CHECK(card.variant_slots.empty());
	CHECK(card.composites_title == "Composites");
	REQUIRE(card.composites.size() == 2);

	const CardLayout layout = ComputeLayout(card, FixedMeasure, 1.0f);
	REQUIRE(layout.right_sections.size() == 1);
	const auto& sec = layout.right_sections[0];
	CHECK(sec.title == "Composites");
	REQUIRE(sec.group_frames.size() == 2);
	REQUIRE(sec.slots.size() == 8);
	// Two 2x2 groups sit side-by-side; adjacent tiles inside each group touch flush (0 px gap).
	CHECK(sec.group_frames[0].y == Catch::Approx(sec.group_frames[1].y));
	CHECK(sec.group_frames[1].x > sec.group_frames[0].x + sec.group_frames[0].w);
	CHECK(sec.slots[0].flush_in_group);
	CHECK(sec.slots[0].slot.item_id == 3733);
	CHECK(sec.slots[1].slot.item_id == 3734);
	CHECK(sec.slots[1].slot_rect.x == Catch::Approx(sec.slots[0].slot_rect.x + sec.slots[0].slot_rect.w));
	CHECK(sec.slots[2].slot.item_id == 3735);
	CHECK(sec.slots[2].slot_rect.y == Catch::Approx(sec.slots[0].slot_rect.y + sec.slots[0].slot_rect.h));

	// Dwarven machine pattern: (2x1), (1x2), (2x1), (1x2) packs into 4 cols x 2 rows with zero Alt headers.
	BrushFactsInput machine;
	machine.name = "dwarven machine";
	machine.kind = "Doodad";
	machine.primary_item_id = 7911;
	machine.doodad_composites = {
		DoodadCompositeInput { .alternative_index = 0, .cells = { { 0, 0, 7911 }, { 1, 0, 7912 } } },
		DoodadCompositeInput { .alternative_index = 1, .cells = { { 0, 0, 7913 }, { 0, 1, 7914 } } },
		DoodadCompositeInput { .alternative_index = 2, .cells = { { 0, 0, 7915 }, { 1, 0, 7916 } } },
		DoodadCompositeInput { .alternative_index = 3, .cells = { { 0, 0, 7917 }, { 0, 1, 7918 } } },
	};
	const CardLayout mlayout = ComputeLayout(BuildBrushCardData(machine), FixedMeasure, 1.0f);
	REQUIRE(mlayout.right_sections.size() == 1);
	const auto& mf = mlayout.right_sections[0].group_frames;
	REQUIRE(mf.size() == 4);
	// Block 2 (2x1) stacks directly below Block 0 (2x1), while Blocks 1 & 3 (1x2) sit side-by-side to their right.
	CHECK(mf[2].x == Catch::Approx(mf[0].x));
	CHECK(mf[2].y > mf[0].y + mf[0].h);
	CHECK(mf[1].y == Catch::Approx(mf[0].y));
	CHECK(mf[3].y == Catch::Approx(mf[0].y));
	CHECK(mf[1].x > mf[0].x + mf[0].w);
	CHECK(mf[3].x > mf[1].x + mf[1].w);
	CHECK(mf[1].w == Catch::Approx(36.0f));
	CHECK(mf[1].h == Catch::Approx(68.0f));

	// 3x2 composite with negative coords (-1..1, 0..1) preserves natural 3x2 connected bounds.
	BrushFactsInput carpet_doodad;
	carpet_doodad.name = "oriental carpet";
	carpet_doodad.kind = "Doodad";
	carpet_doodad.primary_item_id = 1804;
	carpet_doodad.doodad_composites = {
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 1, .y = 1, .item_id = 1808 },
				CompositeCell { .x = -1, .y = 0, .item_id = 1803 },
				CompositeCell { .x = 0, .y = 0, .item_id = 1804 },
				CompositeCell { .x = 1, .y = 0, .item_id = 1805 },
				CompositeCell { .x = -1, .y = 1, .item_id = 1806 },
				CompositeCell { .x = 0, .y = 1, .item_id = 1807 },
			},
		},
	};
	const CardLayout clayout = ComputeLayout(BuildBrushCardData(carpet_doodad), FixedMeasure, 1.0f);
	REQUIRE(clayout.right_sections.size() == 1);
	REQUIRE(clayout.right_sections[0].group_frames.size() == 1);
	CHECK(clayout.right_sections[0].group_frames[0].w == Catch::Approx(3.0f * 32.0f + 4.0f));
	CHECK(clayout.right_sections[0].group_frames[0].h == Catch::Approx(2.0f * 32.0f + 4.0f));
	REQUIRE(clayout.right_sections[0].slots.size() == 6);
	CHECK(clayout.right_sections[0].slots[0].slot.item_id == 1803);
	CHECK(clayout.right_sections[0].slots[5].slot.item_id == 1808);

	// Gray rocks pattern: 7 items (width 8) + (2x1) followed by six (2x2) -> 2x2s pack first, 2x1 last cleanly.
	BrushFactsInput rocks;
	rocks.name = "gray rocks";
	rocks.kind = "Doodad";
	rocks.primary_item_id = 1285;
	rocks.doodad_single_ids = { 1285, 1356, 1304, 3607, 3608, 3615, 3616 };
	rocks.doodad_composites.push_back(DoodadCompositeInput { .alternative_index = 0, .cells = { { 0, 0, 1305 }, { 1, 0, 1306 } } });
	for (uint32_t i = 0; i < 6; ++i) {
		const uint32_t base = 2000 + i * 4;
		rocks.doodad_composites.push_back(DoodadCompositeInput {
			.alternative_index = 0,
			.cells = { { 0, 0, base }, { 1, 0, base + 1 }, { 0, 1, base + 2 }, { 1, 1, base + 3 } },
		});
	}
	const CardData rocks_card = BuildBrushCardData(rocks);
	CHECK(rocks_card.variant_cols == 8);
	CHECK(rocks_card.composites.size() == 7);
	const CardLayout rocks_layout = ComputeLayout(rocks_card, FixedMeasure, 1.0f);
	REQUIRE(rocks_layout.right_sections.size() == 2);
	const auto& rock_frames = rocks_layout.right_sections[1].group_frames;
	REQUIRE(rock_frames.size() == 7);
	// Row 0..1: four 2x2s aligned cleanly across all 8 columns; Row 2..3: two 2x2s + trailing 2x1 top-aligned.
	CHECK(rock_frames[0].h == Catch::Approx(68.0f));
	CHECK(rock_frames[0].y == Catch::Approx(rock_frames[3].y));
	CHECK(rock_frames[3].x > rock_frames[2].x + rock_frames[2].w);
	CHECK(rock_frames[4].y == Catch::Approx(rock_frames[5].y));
	CHECK(rock_frames[4].y == Catch::Approx(rock_frames[6].y));
	CHECK(rock_frames[6].h == Catch::Approx(36.0f));
	CHECK(rock_frames[6].x > rock_frames[5].x + rock_frames[5].w);
}

TEST_CASE("doodad composites expand multi-tile client sprites up-left from XML tile anchor", "[palette_tooltip]") {
	// Rough brown rubble: 2x2 partner sprites spill left/up from (x, y), turning 2x1 and 1x2 XML coords into true 2x2 groups.
	BrushFactsInput rubble;
	rubble.name = "rough brown rubble";
	rubble.kind = "Doodad";
	rubble.primary_item_id = 1323;
	rubble.doodad_single_ids = { 1323 };
	rubble.doodad_composites = {
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 1324, .span_x = 1, .span_y = 1 },
				CompositeCell { .x = 1, .y = 0, .item_id = 1325, .span_x = 2, .span_y = 2 },
			},
		},
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 1326, .span_x = 1, .span_y = 1 },
				CompositeCell { .x = 0, .y = 1, .item_id = 1327, .span_x = 2, .span_y = 2 },
			},
		},
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 1321, .span_x = 1, .span_y = 1 },
				CompositeCell { .x = 1, .y = 1, .item_id = 1322, .span_x = 2, .span_y = 2 },
			},
		},
	};

	const CardLayout rlayout = ComputeLayout(BuildBrushCardData(rubble), FixedMeasure, 1.0f);
	REQUIRE(rlayout.right_sections.size() == 2);
	const auto& sec = rlayout.right_sections[1];
	REQUIRE(sec.group_frames.size() == 3);
	REQUIRE(sec.slots.size() == 6);

	for (const RectF& frame : sec.group_frames) {
		CHECK(frame.w == Catch::Approx(68.0f));
		CHECK(frame.h == Catch::Approx(68.0f));
	}

	// Comp 0 (1324 at (0,1) drawn before 1325 spanning full 64x64 frame).
	CHECK(sec.slots[0].slot.item_id == 1324);
	CHECK(sec.slots[0].slot_rect.w == Catch::Approx(32.0f));
	CHECK(sec.slots[0].slot_rect.h == Catch::Approx(32.0f));
	CHECK(sec.slots[0].slot_rect.y == Catch::Approx(sec.group_frames[0].y + 2.0f + 32.0f));
	CHECK(sec.slots[1].slot.item_id == 1325);
	CHECK(sec.slots[1].slot_rect.x == Catch::Approx(sec.group_frames[0].x + 2.0f));
	CHECK(sec.slots[1].slot_rect.y == Catch::Approx(sec.group_frames[0].y + 2.0f));
	CHECK(sec.slots[1].slot_rect.w == Catch::Approx(64.0f));
	CHECK(sec.slots[1].slot_rect.h == Catch::Approx(64.0f));

	// Comp 1 (1326 shifted right to (1,0) before 1327 spanning full 64x64 frame).
	CHECK(sec.slots[2].slot.item_id == 1326);
	CHECK(sec.slots[2].slot_rect.x == Catch::Approx(sec.group_frames[1].x + 2.0f + 32.0f));
	CHECK(sec.slots[2].slot_rect.y == Catch::Approx(sec.group_frames[1].y + 2.0f));
	CHECK(sec.slots[3].slot.item_id == 1327);
	CHECK(sec.slots[3].slot_rect.w == Catch::Approx(64.0f));
	CHECK(sec.slots[3].slot_rect.h == Catch::Approx(64.0f));

	// Dwarven machine with real 2x2 client sprites: (3x2) and (2x3) pack side-by-side in 6 cols.
	BrushFactsInput machine;
	machine.name = "dwarven machine";
	machine.kind = "Doodad";
	machine.primary_item_id = 7911;
	machine.doodad_composites = {
		DoodadCompositeInput { .cells = { { 0, 0, 7911, 2, 2 }, { 1, 0, 7912, 2, 2 } } },
		DoodadCompositeInput { .cells = { { 0, 0, 7913, 2, 2 }, { 0, 1, 7914, 2, 2 } } },
	};
	const CardLayout mlayout = ComputeLayout(BuildBrushCardData(machine), FixedMeasure, 1.0f);
	REQUIRE(mlayout.right_sections.size() == 1);
	const auto& mf = mlayout.right_sections[0].group_frames;
	REQUIRE(mf.size() == 2);
	CHECK(mf[0].w == Catch::Approx(3.0f * 32.0f + 4.0f));
	CHECK(mf[0].h == Catch::Approx(2.0f * 32.0f + 4.0f));
	CHECK(mf[1].w == Catch::Approx(2.0f * 32.0f + 4.0f));
	CHECK(mf[1].h == Catch::Approx(3.0f * 32.0f + 4.0f));
	CHECK(mf[1].y == Catch::Approx(mf[0].y));
	CHECK(mf[1].x > mf[0].x + mf[0].w);

	// Wide composite (> 8 tiles) must widen pack_cols instead of looping infinitely.
	BrushFactsInput wide;
	wide.name = "wide bridge";
	wide.kind = "Doodad";
	wide.primary_item_id = 9000;
	DoodadCompositeInput wide_comp;
	for (int x = 0; x < 10; ++x) {
		wide_comp.cells.push_back(CompositeCell { .x = x, .y = 0, .item_id = static_cast<uint32_t>(9000 + x) });
	}
	wide.doodad_composites.push_back(std::move(wide_comp));
	const CardLayout wide_layout = ComputeLayout(BuildBrushCardData(wide), FixedMeasure, 1.0f);
	REQUIRE(wide_layout.right_sections.size() == 1);
	REQUIRE(wide_layout.right_sections[0].group_frames.size() == 1);
	CHECK(wide_layout.right_sections[0].group_frames[0].w == Catch::Approx(10.0f * 32.0f + 4.0f));
	CHECK(wide_layout.right_sections[0].group_frames[0].h == Catch::Approx(36.0f));
	CHECK(wide_layout.right_sections[0].slots.size() == 10);
}

TEST_CASE("item tooltip card includes ids, flags, and non-zero stats", "[palette_tooltip]") {
	ItemFactsInput item;
	item.server_id = 2472;
	item.client_id = 3366;
	item.name = "magic plate armor";
	item.armor = 17;
	item.weight_oz = 85.0f;
	item.flags = ItemFlagFacts { .moveable = true, .pickupable = true };
	const CardData card = BuildItemCardData(item);
	CHECK_FALSE(card.two_column);
	CHECK(card.subtitle == "Item  |  SID 2472 / CID 3366");
	REQUIRE(card.stat_lines.size() == 2);
	CHECK(card.stat_lines[0] == "Armor: 17");
	CHECK(card.stat_lines[1] == "Weight: 85.00 oz");
}

TEST_CASE("ComputeLayout places left and right columns without overlap", "[palette_tooltip]") {
	BrushFactsInput ground;
	ground.name = "grass";
	ground.kind = "Ground";
	ground.primary_item_id = 4526;
	ground.variant_ids = { 4526, 4527 };
	ground.flag_items = { ItemFlagFacts {} };
	std::array<uint32_t, 13> border {};
	border[1] = 4542; // N (row 0)
	border[2] = 4543; // E (col 2)
	border[3] = 4544; // S (row 2)
	border[5] = 4546; // CNW
	border[6] = 4547; // CNE
	border[7] = 4548; // CSW
	border[8] = 4549; // CSE
	ground.default_autoborder = border;

	for (const float tile_sz : { 24.0f, 32.0f, 48.0f, 64.0f, 96.0f }) {
		const CardLayout layout = ComputeLayout(BuildBrushCardData(ground), FixedMeasure, 1.0f, LayoutOptions { .tile_size = tile_sz });
		const float expected_scale = std::max(0.85f, tile_sz / 32.0f);
		CHECK(layout.typo.ui_scale == Catch::Approx(expected_scale));
		CHECK(layout.typo.title_font == Catch::Approx(12.5f * expected_scale));
		CHECK(layout.typo.body_font == Catch::Approx(10.5f * expected_scale));
		CHECK(layout.header_slot.w == Catch::Approx(tile_sz + 2.0f));
		CHECK(layout.header_slot.h == Catch::Approx(tile_sz + 2.0f));
		CHECK(layout.header_slot.y + layout.header_slot.h < layout.divider_y);
		CHECK(layout.subtitle_y + layout.typo.subtitle_font < layout.divider_y);
		CHECK(layout.width > 240.0f);
		CHECK(layout.height > 140.0f);
		CHECK(layout.col_divider_x > layout.padding);
		REQUIRE(layout.right_sections.size() == 3);
		for (const auto& badge : layout.flag_badges) {
			CHECK(badge.rect.x + badge.rect.w < layout.col_divider_x);
		}
		const auto& autoborder = layout.right_sections[1];
		const auto& corners = layout.right_sections[2];
		CHECK(corners.title_y == Catch::Approx(autoborder.title_y));
		REQUIRE(!autoborder.slots.empty());
		REQUIRE(corners.slots.size() == 4);
		// Docked Corners column matches exact height of 3-row Default Autoborder grid.
		const float auto_top = autoborder.slots.front().slot_rect.y;
		const float auto_bottom = autoborder.slots.back().slot_rect.y + autoborder.slots.back().slot_rect.h;
		float auto_right = 0.0f;
		for (const auto& ps : autoborder.slots) {
			auto_right = std::max(auto_right, ps.slot_rect.x + ps.slot_rect.w);
		}
		CHECK(corners.slots.front().slot_rect.y == Catch::Approx(auto_top));
		CHECK(corners.slots.back().slot_rect.y + corners.slots.back().slot_rect.h == Catch::Approx(auto_bottom));
		CHECK(corners.slots.front().slot_rect.x > auto_right);
		CHECK(corners.slots.front().slot_rect.x >= layout.right_sections[0].slots[3].slot_rect.x);
		CHECK(corners.slots.front().slot_rect.h == Catch::Approx((tile_sz + 4.0f) * 0.75f));

		for (const auto& sec : layout.right_sections) {
			const float expected_sz = (sec.title == "Corners") ? ((tile_sz + 4.0f) * 0.75f) : (tile_sz + 4.0f);
			for (const auto& ps : sec.slots) {
				CHECK(ps.slot_rect.w == Catch::Approx(expected_sz));
				CHECK(ps.slot_rect.h == Catch::Approx(expected_sz));
				CHECK(ps.slot_rect.x > layout.col_divider_x);
				CHECK(ps.slot_rect.x + ps.slot_rect.w <= layout.width);
				CHECK(ps.slot_rect.y + ps.slot_rect.h <= layout.height);
			}
		}
	}
}

TEST_CASE("HoverDelay respects configurable delay and early timer retries", "[palette_tooltip]") {
	HoverDelay delay;
	const Clock::time_point t0 = Clock::now();
	CHECK(kDefaultHoverDelay == std::chrono::milliseconds(500));
	CHECK_FALSE(delay.Due(t0, kDefaultHoverDelay));

	CHECK(delay.Hover(4, t0));
	CHECK_FALSE(delay.Hover(4, t0 + std::chrono::milliseconds(200)));
	CHECK_FALSE(delay.Due(t0 + std::chrono::milliseconds(499), kDefaultHoverDelay));
	CHECK(delay.Remaining(t0 + std::chrono::milliseconds(490), kDefaultHoverDelay) == std::chrono::milliseconds(10));
	REQUIRE(delay.Due(t0 + kDefaultHoverDelay, kDefaultHoverDelay));
	CHECK(*delay.Due(t0 + kDefaultHoverDelay, kDefaultHoverDelay) == 4);

	delay.MarkShown();
	CHECK_FALSE(delay.Due(t0 + std::chrono::seconds(10), kDefaultHoverDelay));

	// Supports custom user delay (e.g., 1000 ms).
	CHECK(delay.Hover(5, t0));
	const auto custom = std::chrono::milliseconds(1000);
	CHECK_FALSE(delay.Due(t0 + std::chrono::milliseconds(500), custom));
	REQUIRE(delay.Due(t0 + custom, custom));
}
