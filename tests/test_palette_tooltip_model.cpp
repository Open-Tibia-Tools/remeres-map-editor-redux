#include "palette/controls/brush_tooltip_model.h"
#include "ui/controls/hover_delay.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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
	raw.primary_client_id = 3031;
	raw.variant_ids = { 2148 };
	raw.flag_items = { ItemFlagFacts { .moveable = true, .pickupable = true, .stackable = true, .decays = true } };

	const CardData raw_card = BuildBrushCardData(raw);
	CHECK_FALSE(raw_card.two_column);
	CHECK(raw_card.title == "gold coin");
	CHECK(raw_card.subtitle == "RAW  |  SID 2148 / CID 3031");
	CHECK(raw_card.header_item_id == 2148);
	REQUIRE(raw_card.left_fields.size() == 1);
	CHECK(raw_card.left_fields[0].label == "Decays");
	CHECK(raw_card.left_fields[0].value == "Yes");
	CHECK(raw_card.left_fields[0].tone == FieldTone::Accent);
	CHECK(raw_card.variant_slots.empty());
	CHECK(raw_card.spatial_grids.empty());

	BrushFactsInput spawn;
	spawn.name = "Spawn";
	spawn.kind = "Spawn";
	const CardData spawn_card = BuildBrushCardData(spawn);
	CHECK_FALSE(spawn_card.two_column);
	CHECK(spawn_card.subtitle == "Spawn");
	CHECK(spawn_card.attribute_groups.empty());
}

TEST_CASE("ground brush auto-detects 2-column card with variants and 3x3 autoborder", "[palette_tooltip]") {
	BrushFactsInput ground;
	ground.name = "grass";
	ground.kind = "Ground";
	ground.accent = CardAccent::Ground;
	ground.primary_item_id = 4526;
	ground.variant_ids = { 4526, 4527, 4528 };
	ground.flag_items = { ItemFlagFacts {}, ItemFlagFacts {}, ItemFlagFacts {} };

	std::array<uint32_t, 13> border {};
	border[1] = 4542; // N
	border[2] = 4543; // E
	border[3] = 4544; // S
	border[4] = 4545; // W
	border[5] = 4546; // CNW
	border[6] = 4547; // CNE
	border[7] = 4548; // CSW
	border[8] = 4549; // CSE
	border[9] = 4550; // DNW
	border[10] = 4551; // DNE
	border[11] = 4552; // DSE
	border[12] = 4553; // DSW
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

	// 3x3 border places CSE,S,CSW on top row, E,Base,W middle, CNE,N,CNW bottom row (C** priority for Ground/Carpet).
	REQUIRE(card.spatial_grids.size() == 2);
	const SpatialGrid& outer = card.spatial_grids[0];
	CHECK(outer.title == "Default Autoborder");
	CHECK_FALSE(outer.fit_to_previous_height);
	CHECK(outer.cols == 3);
	CHECK(outer.rows == 3);
	REQUIRE(outer.slots.size() == 9);
	CHECK(outer.slots[0].item_id == 4549);
	CHECK(outer.slots[0].tag == "CSE");
	CHECK(outer.slots[0].tag_anchor == TagAnchor::TopLeft);
	CHECK(outer.slots[1].item_id == 4544);
	CHECK(outer.slots[1].tag == "S");
	CHECK(outer.slots[1].tag_anchor == TagAnchor::TopLeft);
	CHECK(outer.slots[2].item_id == 4548);
	CHECK(outer.slots[2].tag == "CSW");
	CHECK(outer.slots[2].tag_anchor == TagAnchor::TopRight);
	CHECK(outer.slots[3].item_id == 4543);
	CHECK(outer.slots[3].tag == "E");
	CHECK(outer.slots[3].tag_anchor == TagAnchor::TopLeft);
	CHECK(outer.slots[4].item_id == 4526);
	CHECK(outer.slots[4].tag == "Base");
	CHECK(outer.slots[5].item_id == 4545);
	CHECK(outer.slots[5].tag == "W");
	CHECK(outer.slots[5].tag_anchor == TagAnchor::TopRight);
	CHECK(outer.slots[6].item_id == 4547);
	CHECK(outer.slots[6].tag == "CNE");
	CHECK(outer.slots[6].tag_anchor == TagAnchor::BottomLeft);
	CHECK(outer.slots[7].item_id == 4542);
	CHECK(outer.slots[7].tag == "N");
	CHECK(outer.slots[7].tag_anchor == TagAnchor::BottomLeft);
	CHECK(outer.slots[8].item_id == 4546);
	CHECK(outer.slots[8].tag == "CNW");
	CHECK(outer.slots[8].tag_anchor == TagAnchor::BottomRight);

	const SpatialGrid& corners = card.spatial_grids[1];
	CHECK(corners.title.empty());
	CHECK(corners.dock_right_of_previous);
	CHECK(corners.fit_to_previous_height);
	CHECK(corners.cols == 1);
	REQUIRE(corners.slots.size() == 4);
	CHECK(corners.slots[0].item_id == 4552);
	CHECK(corners.slots[0].tag == "SE");
	CHECK(corners.slots[0].tag_anchor == TagAnchor::TopLeft);
	CHECK(corners.slots[1].item_id == 4553);
	CHECK(corners.slots[1].tag == "SW");
	CHECK(corners.slots[1].tag_anchor == TagAnchor::TopRight);
	CHECK(corners.slots[2].item_id == 4551);
	CHECK(corners.slots[2].tag == "NE");
	CHECK(corners.slots[2].tag_anchor == TagAnchor::BottomLeft);
	CHECK(corners.slots[3].item_id == 4550);
	CHECK(corners.slots[3].tag == "NW");
	CHECK(corners.slots[3].tag_anchor == TagAnchor::BottomRight);

	// Optional Border prefers D** diagonals in its 3x3 ring without a side corners column.
	BrushFactsInput opt = ground;
	opt.default_autoborder.reset();
	opt.optional_border = border;
	const CardData opt_card = BuildBrushCardData(opt);
	REQUIRE(opt_card.spatial_grids.size() == 1);
	CHECK(opt_card.spatial_grids[0].title == "Optional Border");
	REQUIRE(opt_card.spatial_grids[0].slots.size() == 9);
	CHECK(opt_card.spatial_grids[0].slots[0].tag == "SE");
	CHECK(opt_card.spatial_grids[0].slots[0].item_id == 4552);
	CHECK(opt_card.spatial_grids[0].slots[8].tag == "NW");
	CHECK(opt_card.spatial_grids[0].slots[8].item_id == 4550);

	// align="inner" (e.g. Tibia 7.40 mountain #919 id="3") uses [NW,N,NE / W,Base,E / SW,S,SE] and omits side corners if no C**.
	BrushFactsInput mtn;
	mtn.name = "mountain";
	mtn.kind = "Ground";
	mtn.primary_item_id = 919;
	mtn.default_autoborder_outer = false;
	std::array<uint32_t, 13> mtn_border {};
	mtn_border[2] = 873; // E
	mtn_border[3] = 874; // S
	mtn_border[10] = 873; // DNE
	mtn_border[11] = 877; // DSE
	mtn_border[12] = 874; // DSW
	mtn.default_autoborder = mtn_border;
	const CardData mtn_card = BuildBrushCardData(mtn);
	REQUIRE(mtn_card.spatial_grids.size() == 1);
	const SpatialGrid& mtn_grid = mtn_card.spatial_grids[0];
	REQUIRE(mtn_grid.slots.size() == 9);
	CHECK(mtn_grid.slots[0].item_id == 0);
	CHECK(mtn_grid.slots[0].render_empty_slot);
	CHECK(mtn_grid.slots[1].item_id == 0);
	CHECK(mtn_grid.slots[2].tag == "NE");
	CHECK(mtn_grid.slots[2].item_id == 873);
	CHECK(mtn_grid.slots[3].item_id == 0);
	CHECK(mtn_grid.slots[4].tag == "Base");
	CHECK(mtn_grid.slots[4].item_id == 919);
	CHECK(mtn_grid.slots[5].tag == "E");
	CHECK(mtn_grid.slots[5].item_id == 873);
	CHECK(mtn_grid.slots[6].tag == "SW");
	CHECK(mtn_grid.slots[6].item_id == 874);
	CHECK(mtn_grid.slots[7].tag == "S");
	CHECK(mtn_grid.slots[7].item_id == 874);
	CHECK(mtn_grid.slots[8].tag == "SE");
	CHECK(mtn_grid.slots[8].item_id == 877);

	// Full align="inner" border (e.g. earth) puts D** in 3x3 and C** (CNW, CNE, CSW, CSE) in the docked side column.
	BrushFactsInput earth = ground;
	earth.default_autoborder_outer = false;
	const CardData earth_card = BuildBrushCardData(earth);
	REQUIRE(earth_card.spatial_grids.size() == 2);
	CHECK(earth_card.spatial_grids[0].slots[0].tag == "NW");
	CHECK(earth_card.spatial_grids[0].slots[0].item_id == 4550);
	CHECK(earth_card.spatial_grids[0].slots[2].tag == "NE");
	CHECK(earth_card.spatial_grids[0].slots[2].item_id == 4551);
	CHECK(earth_card.spatial_grids[0].slots[6].tag == "SW");
	CHECK(earth_card.spatial_grids[0].slots[6].item_id == 4553);
	CHECK(earth_card.spatial_grids[0].slots[8].tag == "SE");
	CHECK(earth_card.spatial_grids[0].slots[8].item_id == 4552);
	CHECK(earth_card.spatial_grids[1].dock_right_of_previous);
	CHECK(earth_card.spatial_grids[1].fit_to_previous_height);
	REQUIRE(earth_card.spatial_grids[1].slots.size() == 4);
	CHECK(earth_card.spatial_grids[1].slots[0].tag == "CNW");
	CHECK(earth_card.spatial_grids[1].slots[0].item_id == 4546);
	CHECK(earth_card.spatial_grids[1].slots[3].tag == "CSE");
	CHECK(earth_card.spatial_grids[1].slots[3].item_id == 4549);

	// align="inner" with C** only (!HasDiagCorners) falls back to C** in 3x3 and shows 4 empty wells in the side column.
	BrushFactsInput inner_c_only = ground;
	inner_c_only.default_autoborder_outer = false;
	std::array<uint32_t, 13> c_only {};
	c_only[1] = 357;
	c_only[2] = 358;
	c_only[3] = 356;
	c_only[4] = 359;
	c_only[5] = 362;
	c_only[6] = 363;
	c_only[7] = 361;
	c_only[8] = 360;
	inner_c_only.default_autoborder = c_only;
	const CardData inner_c_card = BuildBrushCardData(inner_c_only);
	REQUIRE(inner_c_card.spatial_grids.size() == 2);
	CHECK(inner_c_card.spatial_grids[0].slots[0].tag == "CNW");
	CHECK(inner_c_card.spatial_grids[0].slots[8].tag == "CSE");
	for (const TileSlot& s : inner_c_card.spatial_grids[1].slots) {
		CHECK(s.render_empty_slot);
	}

	// Partial ground border (like brick roof, vertical: S, W, E, CSW, CSE only) renders empty slots for missing tiles.
	BrushFactsInput roof = ground;
	roof.name = "brick roof, vertical";
	roof.primary_item_id = 929;
	std::array<uint32_t, 13> roof_border {};
	roof_border[2] = 931; // E
	roof_border[3] = 932; // S
	roof_border[4] = 930; // W
	roof_border[7] = 933; // CSW
	roof_border[8] = 934; // CSE
	roof.default_autoborder = roof_border;
	const CardData roof_card = BuildBrushCardData(roof);
	REQUIRE(roof_card.spatial_grids.size() == 2);
	const SpatialGrid& roof_outer = roof_card.spatial_grids[0];
	CHECK(roof_outer.slots[0].item_id == 934);
	CHECK(roof_outer.slots[0].tag == "CSE");
	CHECK(roof_outer.slots[1].item_id == 932);
	CHECK(roof_outer.slots[2].item_id == 933);
	CHECK(roof_outer.slots[2].tag == "CSW");
	CHECK(roof_outer.slots[6].render_empty_slot);
	CHECK(roof_outer.slots[7].render_empty_slot);
	CHECK(roof_outer.slots[8].render_empty_slot);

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
	// Classic 4-piece wall ({Pole, H, V, NW}) resolves a hollow 3x3 room via half_border_table fallback.
	BrushFactsInput wall;
	wall.name = "stone wall";
	wall.kind = "Wall";
	wall.primary_item_id = 1025;
	wall.wall_alignments[0] = 1027; // Pole
	wall.wall_alignments[6] = 1025; // H
	wall.wall_alignments[9] = 1026; // V
	wall.wall_alignments[3] = 1028; // NW
	wall.wall_alignments[14] = 1031; // NT (not part of 3x3 room)
	wall.wall_alignments[15] = 1032; // + (not part of 3x3 room)
	wall.wall_doors = { 1212, 1213 };
	const CardData wall_card = BuildBrushCardData(wall);
	REQUIRE(wall_card.two_column);
	REQUIRE(wall_card.wall_layout_composite.has_value());
	const auto& wall_cells = wall_card.wall_layout_composite->cells;
	REQUIRE(wall_cells.size() == 8);
	// NW->SE diagonal Painter's order: (0,0) Pole, (1,0) H, (0,1) V, (2,0) H, (0,2) V, (2,1) V, (1,2) H, (2,2) NW
	CHECK(wall_cells[0].x == 0);
	CHECK(wall_cells[0].y == 0);
	CHECK(wall_cells[0].item_id == 1027);
	CHECK(wall_cells[1].x == 1);
	CHECK(wall_cells[1].y == 0);
	CHECK(wall_cells[1].item_id == 1025);
	CHECK(wall_cells[2].x == 0);
	CHECK(wall_cells[2].y == 1);
	CHECK(wall_cells[2].item_id == 1026);
	CHECK(wall_cells[3].x == 2);
	CHECK(wall_cells[3].y == 0);
	CHECK(wall_cells[3].item_id == 1025);
	CHECK(wall_cells[4].x == 0);
	CHECK(wall_cells[4].y == 2);
	CHECK(wall_cells[4].item_id == 1026);
	CHECK(wall_cells[7].x == 2);
	CHECK(wall_cells[7].y == 2);
	CHECK(wall_cells[7].item_id == 1028);
	REQUIRE(wall_card.spatial_grids.size() == 1);
	CHECK(wall_card.spatial_grids[0].title == "Doors");
	REQUIRE(wall_card.spatial_grids[0].slots.size() == 2);

	const CardLayout wall_layout = ComputeLayout(wall_card, FixedMeasure, 1.0f);
	REQUIRE(wall_layout.right_sections.size() == 2);
	CHECK(wall_layout.right_sections[0].title == "Wall Layout");
	CHECK(wall_layout.right_sections[1].title == "Doors");
	REQUIRE(wall_layout.right_sections[0].group_frames.size() == 1);
	REQUIRE(wall_layout.right_sections[0].slots.size() == 8);
	CHECK(wall_layout.right_sections[0].group_frames[0].w == Catch::Approx(3.0f * 32.0f + 4.0f));
	CHECK(wall_layout.right_sections[0].group_frames[0].h == Catch::Approx(3.0f * 32.0f + 4.0f));
	CHECK(wall_layout.right_sections[0].slots[0].flush_in_group);
	CHECK(wall_layout.right_sections[0].slots[1].slot_rect.x == Catch::Approx(
		wall_layout.right_sections[0].slots[0].slot_rect.x + wall_layout.right_sections[0].slots[0].slot_rect.w
	));

	// Full diagonal wall (e.g. store counter) maps SE/SW/NE/NW to all 4 corners cleanly.
	BrushFactsInput counter = wall;
	counter.name = "store counter";
	counter.wall_alignments[12] = 1630; // SE
	counter.wall_alignments[10] = 1631; // SW
	counter.wall_alignments[5] = 1628;  // NE
	counter.wall_alignments[3] = 1629;  // NW
	const CardData counter_card = BuildBrushCardData(counter);
	REQUIRE(counter_card.wall_layout_composite.has_value());
	const auto& c_cells = counter_card.wall_layout_composite->cells;
	REQUIRE(c_cells.size() == 8);
	CHECK(c_cells[0].item_id == 1630); // (0,0) SE
	CHECK(c_cells[3].item_id == 1631); // (2,0) SW
	CHECK(c_cells[4].item_id == 1628); // (0,2) NE
	CHECK(c_cells[7].item_id == 1629); // (2,2) NW

	// Mixed 2x2 corners (offset 0,0) and 1x1 straight counters (offset 8,8) align by subtracting offset / 32 * sprite_sz.
	counter.wall_alignment_spans[12] = SpriteSpan { 2, 2, 0, 0 }; // SE
	counter.wall_alignment_spans[10] = SpriteSpan { 2, 2, 0, 0 }; // SW
	counter.wall_alignment_spans[5] = SpriteSpan { 2, 2, 0, 0 };  // NE
	counter.wall_alignment_spans[3] = SpriteSpan { 2, 2, 0, 0 };  // NW
	counter.wall_alignment_spans[6] = SpriteSpan { 1, 1, 8, 8 };  // H
	counter.wall_alignment_spans[9] = SpriteSpan { 1, 1, 8, 8 };  // V
	const CardLayout counter_layout = ComputeLayout(BuildBrushCardData(counter), FixedMeasure, 1.0f);
	REQUIRE(counter_layout.right_sections.size() >= 1);
	const auto& c_slots = counter_layout.right_sections[0].slots;
	REQUIRE(c_slots.size() == 8);
	// SE slot[0] is at (frame_x+2, frame_y+2) size 64x64; top H slot[1] shifts up-left by 8px from tile (64,32) to (56,24).
	CHECK(c_slots[0].slot_rect.w == Catch::Approx(64.0f));
	CHECK(c_slots[1].slot_rect.w == Catch::Approx(32.0f));
	CHECK(c_slots[1].slot_rect.x == Catch::Approx(c_slots[0].slot_rect.x + 56.0f));
	CHECK(c_slots[1].slot_rect.y == Catch::Approx(c_slots[0].slot_rect.y + 24.0f));
	// Left V slot[2] shifts up-left by 8px from tile (32,64) to (24,56).
	CHECK(c_slots[2].slot_rect.x == Catch::Approx(c_slots[0].slot_rect.x + 24.0f));
	CHECK(c_slots[2].slot_rect.y == Catch::Approx(c_slots[0].slot_rect.y + 56.0f));

	// Tall 1x2 wall sprites (32x64) expand the normalized room frame to 3x4 tiles at 1:1 sprite scale.
	BrushFactsInput tall_wall = wall;
	tall_wall.name = "tall brick wall";
	tall_wall.wall_alignment_spans[0] = SpriteSpan { 1, 2 };
	tall_wall.wall_alignment_spans[3] = SpriteSpan { 1, 2 };
	tall_wall.wall_alignment_spans[6] = SpriteSpan { 1, 2 };
	tall_wall.wall_alignment_spans[9] = SpriteSpan { 1, 2 };
	const CardLayout tall_layout = ComputeLayout(BuildBrushCardData(tall_wall), FixedMeasure, 1.0f);
	REQUIRE(tall_layout.right_sections[0].group_frames.size() == 1);
	CHECK(tall_layout.right_sections[0].group_frames[0].w == Catch::Approx(3.0f * 32.0f + 4.0f));
	CHECK(tall_layout.right_sections[0].group_frames[0].h == Catch::Approx(4.0f * 32.0f + 4.0f));
	CHECK(tall_layout.right_sections[0].slots[0].slot_rect.w == Catch::Approx(32.0f));
	CHECK(tall_layout.right_sections[0].slots[0].slot_rect.h == Catch::Approx(64.0f));

	// H/V-only walls (e.g. bridge) and untouchable-only walls fall back to a compact "Wall Pieces" strip.
	BrushFactsInput bridge;
	bridge.name = "bridge";
	bridge.kind = "Wall";
	bridge.primary_item_id = 500;
	bridge.wall_alignments[6] = 500;
	bridge.wall_alignments[9] = 501;
	const CardData bridge_card = BuildBrushCardData(bridge);
	CHECK_FALSE(bridge_card.wall_layout_composite.has_value());
	REQUIRE(bridge_card.spatial_grids.size() == 1);
	CHECK(bridge_card.spatial_grids[0].title == "Wall Pieces");
	REQUIRE(bridge_card.spatial_grids[0].slots.size() == 2);
	CHECK(bridge_card.spatial_grids[0].slots[0].tag == "H");
	CHECK(bridge_card.spatial_grids[0].slots[1].tag == "V");

	BrushFactsInput untouchable;
	untouchable.name = "static fence";
	untouchable.kind = "Wall";
	untouchable.wall_alignments[16] = 600;
	const CardData untouchable_card = BuildBrushCardData(untouchable);
	CHECK_FALSE(untouchable_card.wall_layout_composite.has_value());
	REQUIRE(untouchable_card.spatial_grids.size() == 1);
	CHECK(untouchable_card.spatial_grids[0].title == "Wall Pieces");
	REQUIRE(untouchable_card.spatial_grids[0].slots.size() == 1);
	CHECK(untouchable_card.spatial_grids[0].slots[0].item_id == 600);
	CHECK(untouchable_card.spatial_grids[0].slots[0].tag.empty());

	BrushFactsInput carpet;
	carpet.name = "red carpet";
	carpet.kind = "Carpet";
	carpet.carpet_alignments[1] = 2001;  // N
	carpet.carpet_alignments[2] = 2006; // E
	carpet.carpet_alignments[3] = 2007; // S
	carpet.carpet_alignments[4] = 2008; // W
	carpet.carpet_alignments[5] = 2002;  // CNW only (no dnw..dse)
	carpet.carpet_alignments[6] = 2003;  // CNE
	carpet.carpet_alignments[7] = 2004;  // CSW
	carpet.carpet_alignments[8] = 2005;  // CSE
	carpet.carpet_alignments[13] = 2000; // Ctr
	const CardData carpet_card = BuildBrushCardData(carpet);
	REQUIRE(carpet_card.two_column);
	REQUIRE(carpet_card.spatial_grids.size() == 2);
	CHECK(carpet_card.spatial_grids[0].title == "Carpet Layout");
	CHECK(carpet_card.spatial_grids[0].cols == 3);
	CHECK(carpet_card.spatial_grids[0].rows == 3);
	CHECK(carpet_card.spatial_grids[0].slots[0].item_id == 2005);
	CHECK(carpet_card.spatial_grids[0].slots[0].tag == "CSE");
	CHECK(carpet_card.spatial_grids[0].slots[0].tag_anchor == TagAnchor::TopLeft);
	CHECK(carpet_card.spatial_grids[0].slots[1].item_id == 2007);
	CHECK(carpet_card.spatial_grids[0].slots[1].tag == "S");
	CHECK(carpet_card.spatial_grids[0].slots[2].item_id == 2004);
	CHECK(carpet_card.spatial_grids[0].slots[2].tag == "CSW");
	CHECK(carpet_card.spatial_grids[0].slots[2].tag_anchor == TagAnchor::TopRight);
	CHECK(carpet_card.spatial_grids[0].slots[4].item_id == 2000);
	CHECK(carpet_card.spatial_grids[0].slots[4].tag == "Ctr");
	CHECK(carpet_card.spatial_grids[0].slots[6].item_id == 2003);
	CHECK(carpet_card.spatial_grids[0].slots[6].tag == "CNE");
	CHECK(carpet_card.spatial_grids[0].slots[6].tag_anchor == TagAnchor::BottomLeft);
	CHECK(carpet_card.spatial_grids[0].slots[7].item_id == 2001);
	CHECK(carpet_card.spatial_grids[0].slots[7].tag == "N");
	CHECK(carpet_card.spatial_grids[0].slots[8].item_id == 2002);
	CHECK(carpet_card.spatial_grids[0].slots[8].tag == "CNW");
	CHECK(carpet_card.spatial_grids[0].slots[8].tag_anchor == TagAnchor::BottomRight);
	// Docked Corners column displays 4 empty untitled slots when only one corner set exists.
	const SpatialGrid& carpet_corners = carpet_card.spatial_grids[1];
	CHECK(carpet_corners.title.empty());
	CHECK(carpet_corners.dock_right_of_previous);
	REQUIRE(carpet_corners.slots.size() == 4);
	for (const TileSlot& slot : carpet_corners.slots) {
		CHECK(slot.item_id == 0);
		CHECK(slot.render_empty_slot);
		CHECK_FALSE(slot.IsEmpty());
	}

	// Horizontal strip carpet (e.g. big brown table, horizontal: N, S + CNW..CSE, no W/E) -> 3x2 without Ctr or Corners.
	BrushFactsInput htable_carpet;
	htable_carpet.name = "big brown table, horizontal";
	htable_carpet.kind = "Carpet";
	htable_carpet.carpet_alignments[1] = 1606; // N
	htable_carpet.carpet_alignments[3] = 1603; // S
	htable_carpet.carpet_alignments[5] = 1607; // CNW
	htable_carpet.carpet_alignments[6] = 1605; // CNE
	htable_carpet.carpet_alignments[7] = 1604; // CSW
	htable_carpet.carpet_alignments[8] = 1602; // CSE
	htable_carpet.carpet_alignments[13] = 1606; // Ctr (omitted)
	const CardData htable_card = BuildBrushCardData(htable_carpet);
	REQUIRE(htable_card.spatial_grids.size() == 1);
	CHECK(htable_card.spatial_grids[0].cols == 3);
	CHECK(htable_card.spatial_grids[0].rows == 2);
	REQUIRE(htable_card.spatial_grids[0].slots.size() == 6);
	CHECK(htable_card.spatial_grids[0].slots[0].tag == "CSE");
	CHECK(htable_card.spatial_grids[0].slots[1].tag == "S");
	CHECK(htable_card.spatial_grids[0].slots[2].tag == "CSW");
	CHECK(htable_card.spatial_grids[0].slots[3].tag == "CNE");
	CHECK(htable_card.spatial_grids[0].slots[4].tag == "N");
	CHECK(htable_card.spatial_grids[0].slots[5].tag == "CNW");

	// Vertical strip carpet (e.g. big brown table, vertical: W, E + CNW..CSE, no N/S) -> 2x3 without Ctr or Corners.
	BrushFactsInput vtable_carpet;
	vtable_carpet.name = "big brown table, vertical";
	vtable_carpet.kind = "Carpet";
	vtable_carpet.carpet_alignments[2] = 1610; // E
	vtable_carpet.carpet_alignments[4] = 1611; // W
	vtable_carpet.carpet_alignments[5] = 1613; // CNW
	vtable_carpet.carpet_alignments[6] = 1612; // CNE
	vtable_carpet.carpet_alignments[7] = 1609; // CSW
	vtable_carpet.carpet_alignments[8] = 1608; // CSE
	vtable_carpet.carpet_alignments[13] = 1611; // Ctr (omitted)
	const CardData vtable_card = BuildBrushCardData(vtable_carpet);
	REQUIRE(vtable_card.spatial_grids.size() == 1);
	CHECK(vtable_card.spatial_grids[0].cols == 2);
	CHECK(vtable_card.spatial_grids[0].rows == 3);
	REQUIRE(vtable_card.spatial_grids[0].slots.size() == 6);
	CHECK(vtable_card.spatial_grids[0].slots[0].tag == "CSE");
	CHECK(vtable_card.spatial_grids[0].slots[1].tag == "CSW");
	CHECK(vtable_card.spatial_grids[0].slots[2].tag == "E");
	CHECK(vtable_card.spatial_grids[0].slots[3].tag == "W");
	CHECK(vtable_card.spatial_grids[0].slots[4].tag == "CNE");
	CHECK(vtable_card.spatial_grids[0].slots[5].tag == "CNW");

	// Table layout shows spaced horizontal [W, H, E] alongside full-size vertical [N, V, S], and omits Alone.
	BrushFactsInput table;
	table.name = "decorative altar";
	table.kind = "Table";
	table.table_alignments[0] = 2606; // N
	table.table_alignments[1] = 2607; // S
	table.table_alignments[2] = 2609; // E
	table.table_alignments[3] = 2608; // W
	table.table_alignments[4] = 2615; // H
	table.table_alignments[5] = 2614; // V
	table.table_alignments[6] = 2615; // Alone (omitted)
	const CardData table_card = BuildBrushCardData(table);
	REQUIRE(table_card.two_column);
	REQUIRE(table_card.spatial_grids.size() == 2);
	const SpatialGrid& th = table_card.spatial_grids[0];
	CHECK(th.title == "Table Layout");
	CHECK_FALSE(th.fit_to_previous_height);
	CHECK(th.cols == 3);
	CHECK(th.rows == 1);
	REQUIRE(th.slots.size() == 3);
	CHECK(th.slots[0].item_id == 2608);
	CHECK(th.slots[0].tag == "W");
	CHECK(th.slots[1].item_id == 2615);
	CHECK(th.slots[1].tag == "H");
	CHECK(th.slots[2].item_id == 2609);
	CHECK(th.slots[2].tag == "E");
	const SpatialGrid& tv = table_card.spatial_grids[1];
	CHECK(tv.title.empty());
	CHECK(tv.dock_right_of_previous);
	CHECK_FALSE(tv.fit_to_previous_height);
	CHECK(tv.cols == 1);
	CHECK(tv.rows == 3);
	REQUIRE(tv.slots.size() == 3);
	CHECK(tv.slots[0].item_id == 2606);
	CHECK(tv.slots[0].tag == "N");
	CHECK(tv.slots[1].item_id == 2614);
	CHECK(tv.slots[1].tag == "V");
	CHECK(tv.slots[2].item_id == 2607);
	CHECK(tv.slots[2].tag == "S");

	const CardLayout table_layout = ComputeLayout(table_card, FixedMeasure, 1.0f, LayoutOptions {.tile_size = 32.0f});
	REQUIRE(table_layout.right_sections.size() == 2);
	const auto& table_v_sec = table_layout.right_sections[1];
	REQUIRE(table_v_sec.slots.size() == 3);
	CHECK(table_v_sec.slots[0].slot_rect.w == Catch::Approx(36.0f));
	CHECK(table_v_sec.slots[0].slot_rect.h == Catch::Approx(36.0f));
	CHECK(table_v_sec.slots[1].slot_rect.y - (table_v_sec.slots[0].slot_rect.y + table_v_sec.slots[0].slot_rect.h) == Catch::Approx(2.0f));
	CHECK(table_v_sec.slots[2].slot_rect.y + table_v_sec.slots[2].slot_rect.h <= table_layout.height);
	CHECK(table_layout.col_divider_bottom >= table_v_sec.slots[2].slot_rect.y + table_v_sec.slots[2].slot_rect.h);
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

	// Upper floor (z = -1) in doodad composites projects upward-left by (-z, -z) and draws last (on top).
	BrushFactsInput ramp;
	ramp.name = "ramp";
	ramp.kind = "Doodad";
	ramp.primary_item_id = 1395;
	ramp.doodad_composites = {
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 1394, .span_x = 2, .span_y = 2, .z = 0 },
				CompositeCell { .x = 0, .y = 0, .item_id = 459, .span_x = 1, .span_y = 1, .z = -1 },
				CompositeCell { .x = 0, .y = 1, .item_id = 1395, .span_x = 2, .span_y = 2, .z = 0 },
			},
		},
	};
	const CardLayout ramp_layout = ComputeLayout(BuildBrushCardData(ramp), FixedMeasure, 1.0f);
	REQUIRE(ramp_layout.right_sections.size() == 1);
	REQUIRE(ramp_layout.right_sections[0].group_frames.size() == 1);
	const RectF rf = ramp_layout.right_sections[0].group_frames[0];
	CHECK(rf.w == Catch::Approx(2.0f * 32.0f + 4.0f));
	CHECK(rf.h == Catch::Approx(3.0f * 32.0f + 4.0f));
	REQUIRE(ramp_layout.right_sections[0].slots.size() == 3);
	// Lower floor ramp sprites draw first; upper floor z=-1 stair (459) projects to top-left (0,0) and draws last.
	CHECK(ramp_layout.right_sections[0].slots[0].slot.item_id == 1394);
	CHECK(ramp_layout.right_sections[0].slots[1].slot.item_id == 1395);
	CHECK(ramp_layout.right_sections[0].slots[2].slot.item_id == 459);
	CHECK(ramp_layout.right_sections[0].slots[2].slot_rect.x == Catch::Approx(rf.x + 2.0f));
	CHECK(ramp_layout.right_sections[0].slots[2].slot_rect.y == Catch::Approx(rf.y + 2.0f));
	CHECK(ramp_layout.right_sections[0].slots[2].slot_rect.w == Catch::Approx(32.0f));
}

TEST_CASE("FormatTypeSubtitle joins kind and SID/CID cleanly without empty separators", "[palette_tooltip]") {
	CHECK(FormatTypeSubtitle("Ground", 4526, 106) == "Ground  |  SID 4526 / CID 106");
	CHECK(FormatTypeSubtitle("Ground", 4526, 0) == "Ground  |  #4526");
	CHECK(FormatTypeSubtitle("Item", 2472, 0) == "Item  |  #2472");
	CHECK(FormatTypeSubtitle("Item", 0, 3031) == "Item  |  CID 3031");
	CHECK(FormatTypeSubtitle({}, 100, 200) == "SID 100 / CID 200");
	CHECK(FormatTypeSubtitle({}, 100, 0) == "#100");
	CHECK(FormatTypeSubtitle("Spawn", 0, 0) == "Spawn");
	CHECK(FormatTypeSubtitle({}, 0, 0).empty());
}

TEST_CASE("DescribeFlags reports directional floor changes, special roles, and attribute tones", "[palette_tooltip]") {
	const auto stairs = DescribeFlags({
		.unpassable = false,
		.floor_change_north = true,
		.floor_change = true,
		.is_container = true,
		.is_teleport = true,
		.is_depot = true,
		.has_elevation = true,
		.full_tile = true,
		.readable = true,
		.writeable = true,
		.force_use = true,
		.dist_read = true,
		.rotatable = true,
		.hangable = true,
		.hook_south = true,
		.hook_east = true,
	});
	CHECK(std::ranges::find(stairs, "Floor change: North") != stairs.end());
	CHECK(std::ranges::find(stairs, "Floor change") == stairs.end());
	CHECK(std::ranges::find(stairs, "Teleport") != stairs.end());
	CHECK(std::ranges::find(stairs, "Depot") != stairs.end());
	CHECK(std::ranges::find(stairs, "Container") != stairs.end());

	const auto generic_fc = DescribeFlags({ .floor_change = true });
	CHECK(std::ranges::find(generic_fc, "Floor change") != generic_fc.end());

	CHECK(ToneForAttribute("Walkable") == AttributeTone::Positive);
	CHECK(ToneForAttribute("Unpassable") == AttributeTone::Warning);
	CHECK(ToneForAttribute("Floor change: Down") == AttributeTone::Accent);
	CHECK(ToneForAttribute("Bed") == AttributeTone::Accent);
	CHECK(ToneForAttribute("Rotatable") == AttributeTone::Neutral);
}

TEST_CASE("item and brush tooltip cards include Light, Minimap, Decays, and Rotate to grid", "[palette_tooltip]") {
	ItemFactsInput item;
	item.server_id = 2472;
	item.client_id = 3366;
	item.name = "red lamp";
	item.flags = ItemFlagFacts {
		.moveable = true,
		.is_magic_field = false,
		.is_bed = false,
		.rotatable = true,
		.decays = true,
	};
	item.visual = ItemVisualFacts {
		.has_light = true,
		.light_intensity = 7,
		.light_color = 206,
		.light_swatch = RgbColor { 255, 180, 90 },
		.has_minimap_color = true,
		.minimap_color = 186,
		.minimap_swatch = RgbColor { 210, 40, 40 },
	};
	item.rotate_to_ids = { 2473, 2474, 2475 };

	const CardData card = BuildItemCardData(item);
	CHECK(card.two_column);
	CHECK(card.subtitle == "Item  |  SID 2472 / CID 3366");
	REQUIRE(card.left_fields.size() == 3);
	CHECK(card.left_fields[0].label == "Light");
	CHECK(card.left_fields[0].value.empty());
	REQUIRE(card.left_fields[0].swatch.has_value());
	CHECK(card.left_fields[1].label == "Minimap");
	CHECK(card.left_fields[1].value.empty());
	REQUIRE(card.left_fields[1].swatch.has_value());
	CHECK(card.left_fields[2].label == "Decays");
	CHECK(card.left_fields[2].value == "Yes");
	CHECK(card.left_fields[2].tone == FieldTone::Accent);
	REQUIRE(card.attribute_groups.size() == 1);
	CHECK(card.attribute_groups[0].title == "Attributes");
	REQUIRE(card.spatial_grids.size() == 1);
	CHECK(card.spatial_grids[0].title == "Rotate to");
	CHECK(card.spatial_grids[0].cols == 3);
	CHECK(card.spatial_grids[0].rows == 1);
	REQUIRE(card.spatial_grids[0].slots.size() == 3);
	CHECK(card.spatial_grids[0].slots[0].item_id == 2473);
	CHECK(card.spatial_grids[0].slots[2].item_id == 2475);

	// Non-ground rotatable doodad keeps Items grid before appending Rotate to.
	BrushFactsInput chair;
	chair.name = "wooden chair";
	chair.kind = "Doodad";
	chair.primary_item_id = 1650;
	chair.variant_ids = { 1650, 1651 };
	chair.flag_items = { ItemFlagFacts { .moveable = true, .rotatable = true } };
	chair.rotate_to_ids = { 1651, 1652, 1653 };
	const CardData chair_card = BuildBrushCardData(chair);
	CHECK(chair_card.variants_title == "Items");
	REQUIRE(chair_card.spatial_grids.size() == 1);
	CHECK(chair_card.spatial_grids[0].title == "Rotate to");

	// Empty flags omit divider and Attributes heading cleanly.
	BrushFactsInput spawn;
	spawn.name = "Spawn";
	spawn.kind = "Spawn";
	const CardLayout spawn_layout = ComputeLayout(BuildBrushCardData(spawn), FixedMeasure, 1.0f);
	CHECK_FALSE(spawn_layout.left_divider.has_value());
	CHECK(spawn_layout.attribute_groups.empty());
}

TEST_CASE("tooltip decay status, compact durations, and Decays to chain render empty and item slots", "[palette_tooltip]") {
	CHECK(FormatCompactDuration(0).empty());
	CHECK(FormatCompactDuration(45) == "45s");
	CHECK(FormatCompactDuration(120) == "2m");
	CHECK(FormatCompactDuration(150) == "2m 30s");
	CHECK(FormatCompactDuration(3600) == "1h");
	CHECK(FormatCompactDuration(5400) == "1h 30m");

	// Transforming multi-step chain: lit torch -> burnt-down -> stub.
	ItemFactsInput torch;
	torch.server_id = 2050;
	torch.client_id = 2920;
	torch.name = "lit torch";
	torch.flags = ItemFlagFacts { .moveable = true, .pickupable = true, .decays = true };
	torch.decay = DecaySummary {
		.status = DecayStatus::Transforms,
		.total_duration_seconds = 600,
		.target_ids = { 2051, 2052 },
		.terminates_empty = false,
		.source_item_id = 2050,
	};
	const CardData torch_card = BuildItemCardData(torch);
	CHECK(torch_card.two_column);
	REQUIRE(torch_card.left_fields.size() == 1);
	CHECK(torch_card.left_fields[0].label == "Decays");
	CHECK(torch_card.left_fields[0].value == "Transforms (10m)");
	CHECK(torch_card.left_fields[0].tone == FieldTone::Accent);
	REQUIRE(torch_card.spatial_grids.size() == 1);
	CHECK(torch_card.spatial_grids[0].title == "Decays to");
	CHECK(torch_card.spatial_grids[0].cols == 1);
	CHECK(torch_card.spatial_grids[0].rows == 1);
	REQUIRE(torch_card.spatial_grids[0].slots.size() == 1);
	CHECK(torch_card.spatial_grids[0].slots[0].item_id == 2050);
	REQUIRE(torch_card.spatial_grids[0].animated_frames.size() == 3);
	CHECK(torch_card.spatial_grids[0].animated_frames[0].item_id == 2050);
	CHECK(torch_card.spatial_grids[0].animated_frames[1].item_id == 2051);
	CHECK(torch_card.spatial_grids[0].animated_frames[2].item_id == 2052);

	// Vanishing item directly (decayTo = 0) cycles source -> empty in a single animated slot.
	ItemFactsInput spark;
	spark.server_id = 1492;
	spark.client_id = 2123;
	spark.name = "fire field";
	spark.flags = ItemFlagFacts { .decays = true };
	spark.decay = DecaySummary {
		.status = DecayStatus::Vanishes,
		.total_duration_seconds = 120,
		.target_ids = {},
		.terminates_empty = true,
		.source_item_id = 1492,
	};
	const CardData spark_card = BuildItemCardData(spark);
	CHECK(spark_card.two_column);
	REQUIRE(spark_card.left_fields.size() == 1);
	CHECK(spark_card.left_fields[0].value == "Vanishes (2m)");
	REQUIRE(spark_card.spatial_grids.size() == 1);
	CHECK(spark_card.spatial_grids[0].title == "Decays to");
	CHECK(spark_card.spatial_grids[0].cols == 1);
	REQUIRE(spark_card.spatial_grids[0].slots.size() == 1);
	CHECK(spark_card.spatial_grids[0].slots[0].item_id == 1492);
	REQUIRE(spark_card.spatial_grids[0].animated_frames.size() == 2);
	CHECK(spark_card.spatial_grids[0].animated_frames[0].item_id == 1492);
	CHECK(spark_card.spatial_grids[0].animated_frames[1].empty_label == "empty");
	CHECK_FALSE(spark_card.spatial_grids[0].animated_frames[1].IsEmpty());

	// Without source_item_id, a direct decayTo = 0 renders a single static "empty" slot (no animation frames > 1).
	ItemFactsInput bare_vanish = spark;
	bare_vanish.decay.source_item_id = 0;
	const CardData bare_card = BuildItemCardData(bare_vanish);
	REQUIRE(bare_card.spatial_grids.size() == 1);
	REQUIRE(bare_card.spatial_grids[0].slots.size() == 1);
	CHECK(bare_card.spatial_grids[0].slots[0].empty_label == "empty");
	REQUIRE(bare_card.spatial_grids[0].animated_frames.size() == 1);

	// Partial brush decay summarizes decaying variant share alongside source -> target -> empty animation frames.
	BrushFactsInput corpse_brush;
	corpse_brush.name = "fields";
	corpse_brush.kind = "Doodad";
	corpse_brush.primary_item_id = 1492;
	corpse_brush.primary_flags = ItemFlagFacts { .decays = true };
	corpse_brush.flag_items = { ItemFlagFacts {}, ItemFlagFacts {} };
	corpse_brush.decay = DecaySummary {
		.status = DecayStatus::Vanishes,
		.total_duration_seconds = 120,
		.target_ids = { 1493 },
		.terminates_empty = true,
		.source_item_id = 1492,
	};
	const CardData cb_card = BuildBrushCardData(corpse_brush);
	REQUIRE(cb_card.left_fields.size() == 1);
	CHECK(cb_card.left_fields[0].value == "Vanishes (1/3)");
	REQUIRE(cb_card.spatial_grids.size() == 1);
	CHECK(cb_card.spatial_grids[0].title == "Decays to");
	CHECK(cb_card.spatial_grids[0].cols == 1);
	REQUIRE(cb_card.spatial_grids[0].slots.size() == 1);
	REQUIRE(cb_card.spatial_grids[0].animated_frames.size() == 3);
	CHECK(cb_card.spatial_grids[0].animated_frames[0].item_id == 1492);
	CHECK(cb_card.spatial_grids[0].animated_frames[1].item_id == 1493);
	CHECK(cb_card.spatial_grids[0].animated_frames[2].empty_label == "empty");
}

TEST_CASE("multi-item brush splits attributes into Main brush and Others and packs 8x 2x2 composites into 4x2", "[palette_tooltip]") {
	BrushFactsInput rocks;
	rocks.name = "kamienie";
	rocks.kind = "Doodad";
	rocks.primary_item_id = 1304;
	rocks.primary_client_id = 1791;
	rocks.doodad_single_ids = { 1304, 1305, 1306, 1307 };
	rocks.primary_flags = ItemFlagFacts { .unpassable = false, .moveable = true, .pickupable = true };
	rocks.flag_items = {
		ItemFlagFacts { .unpassable = false, .moveable = true, .pickupable = true },
		ItemFlagFacts { .unpassable = true, .moveable = false, .has_elevation = true, .decays = true },
	};
	for (uint32_t i = 0; i < 8; ++i) {
		const uint32_t base = 3000 + i * 4;
		rocks.doodad_composites.push_back(DoodadCompositeInput {
			.alternative_index = static_cast<int>(i),
			.cells = { { 0, 0, base }, { 1, 0, base + 1 }, { 0, 1, base + 2 }, { 1, 1, base + 3 } },
		});
	}

	const CardData card = BuildBrushCardData(rocks);
	REQUIRE(card.two_column);
	REQUIRE(card.left_fields.size() == 1);
	CHECK(card.left_fields[0].label == "Decays");
	CHECK(card.left_fields[0].value == "1 of 3");
	REQUIRE(card.attribute_groups.size() == 2);
	CHECK(card.attribute_groups[0].title == "Main brush");
	CHECK(card.attribute_groups[0].flags == std::vector<std::string_view> { "Walkable", "Moveable", "Pickupable" });
	CHECK(card.attribute_groups[1].title == "Others");
	CHECK(card.attribute_groups[1].flags == std::vector<std::string_view> { "Unpassable", "Unmovable", "Has elevation" });

	const CardLayout layout = ComputeLayout(card, FixedMeasure, 1.0f);
	REQUIRE(layout.left_fields_header.has_value());
	CHECK(layout.left_fields_header->text == "Properties");
	REQUIRE(layout.attribute_groups.size() == 2);
	CHECK(layout.attribute_groups[0].header.text == "Main brush");
	CHECK(layout.attribute_groups[1].header.text == "Others");
	CHECK(layout.attribute_groups[1].header.y > layout.attribute_groups[0].items.back().y + 14.0f);
	// Left column stays compact in 2-column mode instead of stretching to fit header text width.
	CHECK(layout.col_divider_x < 140.0f);

	// 8x (2x2) composites pack 4 per row across 2 rows, and Band 1 / Band 2 headers align across columns.
	REQUIRE(layout.right_sections.size() == 2);
	CHECK(layout.left_fields_header->y == Catch::Approx(layout.right_sections[0].title_y));
	CHECK(layout.attribute_groups[0].header.y == Catch::Approx(layout.right_sections[1].title_y));
	const auto& frames = layout.right_sections[1].group_frames;
	REQUIRE(frames.size() == 8);
	CHECK(frames[0].y == Catch::Approx(frames[3].y));
	CHECK(frames[4].y > frames[0].y + frames[0].h);
	CHECK(frames[4].y == Catch::Approx(frames[7].y));

	// Uniform variants omit "Others" and keep single "Attributes" section.
	BrushFactsInput uniform;
	uniform.name = "grass";
	uniform.kind = "Ground";
	uniform.primary_item_id = 4526;
	uniform.primary_flags = ItemFlagFacts { .full_tile = true };
	uniform.flag_items = { ItemFlagFacts { .full_tile = true }, ItemFlagFacts { .full_tile = true } };
	const CardData uniform_card = BuildBrushCardData(uniform);
	REQUIRE(uniform_card.attribute_groups.size() == 1);
	CHECK(uniform_card.attribute_groups[0].title == "Attributes");
}

TEST_CASE("Properties header and Band-2 headings align cleanly across columns", "[palette_tooltip]") {
	// Non-ground Carpet brush uses "Variants" title and aligns Properties == Variants and Attributes == Carpet Layout.
	BrushFactsInput table_carpet;
	table_carpet.name = "big brown table, vertical";
	table_carpet.kind = "Carpet";
	table_carpet.accent = CardAccent::Carpet;
	table_carpet.primary_item_id = 1611;
	table_carpet.primary_client_id = 2311;
	table_carpet.variant_ids = { 1611, 1612, 1613, 1614, 1615 };
	table_carpet.primary_flags = ItemFlagFacts { .unpassable = true, .has_elevation = true };
	table_carpet.visual = ItemVisualFacts {
		.has_minimap_color = true,
		.minimap_color = 186,
		.minimap_swatch = RgbColor { 220, 60, 0 },
	};
	table_carpet.carpet_alignments[2] = 1612; // E -> vertical 2x3 strip without N/S
	table_carpet.carpet_alignments[4] = 1614; // W
	table_carpet.carpet_alignments[5] = 1615; // CNW
	table_carpet.carpet_alignments[6] = 1616; // CNE
	table_carpet.carpet_alignments[7] = 1617; // CSW
	table_carpet.carpet_alignments[8] = 1618; // CSE

	const CardData carpet_card = BuildBrushCardData(table_carpet);
	CHECK(carpet_card.variants_title == "Variants");
	const CardLayout carpet_layout = ComputeLayout(carpet_card, FixedMeasure, 1.0f);
	REQUIRE(carpet_layout.left_fields_header.has_value());
	CHECK(carpet_layout.left_fields_header->text == "Properties");
	REQUIRE(carpet_layout.attribute_groups.size() == 1);
	REQUIRE(carpet_layout.right_sections.size() == 2);
	CHECK(carpet_layout.left_fields_header->y == Catch::Approx(carpet_layout.right_sections[0].title_y));
	CHECK(carpet_layout.attribute_groups[0].header.y == Catch::Approx(carpet_layout.right_sections[1].title_y));
	REQUIRE(carpet_layout.left_divider.has_value());
	CHECK(carpet_layout.left_divider->y < carpet_layout.attribute_groups[0].header.y);

	// Docked 1x3 vertical column beside 3x1 Table Layout must NOT trigger Band-2 sync with Rotate to.
	BrushFactsInput table_with_rot;
	table_with_rot.name = "wooden table";
	table_with_rot.kind = "Table";
	table_with_rot.accent = CardAccent::Table;
	table_with_rot.primary_item_id = 1616;
	table_with_rot.primary_flags = ItemFlagFacts { .unpassable = true };
	table_with_rot.visual = ItemVisualFacts {
		.has_minimap_color = true,
		.minimap_color = 120,
		.minimap_swatch = RgbColor { 150, 90, 40 },
	};
	table_with_rot.table_alignments = { 0, 1616, 1617, 1618, 1619, 1620, 1621 };
	table_with_rot.rotate_to_ids = { 1622 };
	const CardLayout tbl_layout = ComputeLayout(BuildBrushCardData(table_with_rot), FixedMeasure, 1.0f);
	REQUIRE(tbl_layout.right_sections.size() == 3);
	REQUIRE(tbl_layout.attribute_groups.size() == 1);
	CHECK(tbl_layout.attribute_groups[0].header.y < tbl_layout.right_sections[2].title_y);

	// Empty left_fields omits Properties and starts Attributes at top aligned with right_sections[0].
	table_carpet.visual = ItemVisualFacts {};
	const CardLayout no_props = ComputeLayout(BuildBrushCardData(table_carpet), FixedMeasure, 1.0f);
	CHECK_FALSE(no_props.left_fields_header.has_value());
	CHECK_FALSE(no_props.left_divider.has_value());
	REQUIRE(no_props.attribute_groups.size() == 1);
	CHECK(no_props.attribute_groups[0].header.y == Catch::Approx(no_props.right_sections[0].title_y));
}

TEST_CASE("ComputeLayout places left and right columns without overlap", "[palette_tooltip]") {
	BrushFactsInput ground;
	ground.name = "grass";
	ground.kind = "Ground";
	ground.primary_item_id = 4526;
	ground.primary_client_id = 106;
	ground.variant_ids = { 4526, 4527 };
	ground.flag_items = { ItemFlagFacts {} };
	ground.visual = ItemVisualFacts {
		.has_minimap_color = true,
		.minimap_color = 24,
		.minimap_swatch = RgbColor { 0, 204, 0 },
	};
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
		CHECK(layout.width > 200.0f);
		CHECK(layout.height > 140.0f);
		CHECK(layout.col_divider_x > layout.padding);
		CHECK(layout.width > layout.col_divider_x + layout.padding);
		REQUIRE(layout.left_fields_header.has_value());
		CHECK(layout.left_fields_header->text == "Properties");
		REQUIRE(layout.left_fields.size() == 1);
		CHECK(layout.left_fields[0].value.empty());
		CHECK(layout.left_divider.has_value());
		REQUIRE(layout.attribute_groups.size() == 1);
		CHECK(layout.attribute_groups[0].header.text == "Attributes");
		REQUIRE(layout.attribute_groups[0].items.size() == 2);
		for (const auto& attr : layout.attribute_groups[0].items) {
			CHECK(attr.dot_cx > layout.padding);
			CHECK(attr.text_x > attr.dot_cx);
			CHECK(attr.text_x < layout.col_divider_x);
		}
		REQUIRE(layout.right_sections.size() == 3);
		CHECK(layout.left_fields_header->y == Catch::Approx(layout.right_sections[0].title_y));
		CHECK(layout.attribute_groups[0].header.y == Catch::Approx(layout.right_sections[1].title_y));
		const auto& autoborder = layout.right_sections[1];
		const auto& corners = layout.right_sections[2];
		CHECK(corners.title_y == Catch::Approx(autoborder.title_y));
		REQUIRE(autoborder.group_frames.empty());
		REQUIRE(autoborder.slots.size() == 9);
		REQUIRE(corners.slots.size() == 4);
		// Spaced 3x3 autoborder separates slots by ~2px * k; docked Corners aligns top/bottom with the 3x3 grid.
		const float k = std::clamp(tile_sz / 32.0f, 0.85f, 3.0f);
		const float auto_top = autoborder.slots.front().slot_rect.y;
		const float auto_bottom = autoborder.slots.back().slot_rect.y + autoborder.slots.back().slot_rect.h;
		const float auto_right = autoborder.slots[2].slot_rect.x + autoborder.slots[2].slot_rect.w;
		CHECK(corners.slots.front().slot_rect.y == Catch::Approx(auto_top));
		CHECK(corners.slots.back().slot_rect.y + corners.slots.back().slot_rect.h == Catch::Approx(auto_bottom));
		CHECK(corners.slots.front().slot_rect.x > auto_right);
		CHECK(
			autoborder.slots[1].slot_rect.x - (autoborder.slots[0].slot_rect.x + autoborder.slots[0].slot_rect.w) == Catch::Approx(2.0f * k)
		);
		CHECK(
			autoborder.slots[3].slot_rect.y - (autoborder.slots[0].slot_rect.y + autoborder.slots[0].slot_rect.h) == Catch::Approx(2.0f * k)
		);

		for (const auto& ps : autoborder.slots) {
			CHECK_FALSE(ps.flush_in_group);
			CHECK(ps.slot_rect.w == Catch::Approx(tile_sz + 4.0f));
			CHECK(ps.slot_rect.h == Catch::Approx(tile_sz + 4.0f));
		}
		for (const auto& sec : layout.right_sections) {
			for (const auto& ps : sec.slots) {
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

TEST_CASE("SelectAnimatedFrameIndex handles degenerate and wrapping steps", "[palette_tooltip]") {
	CHECK(SelectAnimatedFrameIndex(0, 0) == 0);
	CHECK(SelectAnimatedFrameIndex(0, 5) == 0);
	CHECK(SelectAnimatedFrameIndex(1, 0) == 0);
	CHECK(SelectAnimatedFrameIndex(1, 42) == 0);
	CHECK(SelectAnimatedFrameIndex(3, 0) == 0);
	CHECK(SelectAnimatedFrameIndex(3, 1) == 1);
	CHECK(SelectAnimatedFrameIndex(3, 2) == 2);
	CHECK(SelectAnimatedFrameIndex(3, 3) == 0);
	CHECK(SelectAnimatedFrameIndex(3, 10) == 1);
}

TEST_CASE("ComputeLayout preserves full animated Decays to sequence across both layout paths", "[palette_tooltip]") {
	// Path 1: variant_slots empty (item tooltip / RAW brush) with a 12-frame (>8) chain.
	ItemFactsInput long_chain;
	long_chain.server_id = 5000;
	long_chain.name = "aging cauldron";
	long_chain.flags = ItemFlagFacts { .decays = true };
	long_chain.decay = DecaySummary {
		.status = DecayStatus::Vanishes,
		.total_duration_seconds = 3600,
		.target_ids = { 5001, 5002, 5003, 5004, 5005, 5006, 5007, 5008, 5009, 5010 },
		.terminates_empty = true,
		.source_item_id = 5000,
	};
	const CardLayout item_layout = ComputeLayout(BuildItemCardData(long_chain), FixedMeasure, 1.0f);
	REQUIRE(item_layout.right_sections.size() == 1);
	const auto& item_sec = item_layout.right_sections[0];
	CHECK(item_sec.title == "Decays to");
	CHECK(item_sec.slots.size() == 1);
	REQUIRE(item_sec.animated_frames.size() == 12);
	CHECK(item_sec.animated_frames.front().item_id == 5000);
	CHECK(item_sec.animated_frames[10].item_id == 5010);
	CHECK(item_sec.animated_frames.back().empty_label == "empty");

	// Path 2: variant_slots non-empty (brush with variants + subsequent Decays to section).
	BrushFactsInput brush_decay;
	brush_decay.name = "burning turf";
	brush_decay.kind = "Doodad";
	brush_decay.accent = CardAccent::Doodad;
	brush_decay.primary_item_id = 100;
	brush_decay.variant_ids = { 100, 101 };
	brush_decay.primary_flags = ItemFlagFacts { .decays = true };
	brush_decay.decay = DecaySummary {
		.status = DecayStatus::Transforms,
		.total_duration_seconds = 60,
		.target_ids = { 102, 103 },
		.terminates_empty = false,
		.source_item_id = 100,
	};
	const CardLayout brush_layout = ComputeLayout(BuildBrushCardData(brush_decay), FixedMeasure, 1.0f);
	REQUIRE(brush_layout.right_sections.size() == 2);
	CHECK(brush_layout.right_sections[0].title == "Items");
	CHECK(brush_layout.right_sections[0].animated_frames.empty());
	const auto& decay_sec = brush_layout.right_sections[1];
	CHECK(decay_sec.title == "Decays to");
	CHECK(decay_sec.slots.size() == 1);
	REQUIRE(decay_sec.animated_frames.size() == 3);
	CHECK(decay_sec.animated_frames[0].item_id == 100);
	CHECK(decay_sec.animated_frames[1].item_id == 102);
	CHECK(decay_sec.animated_frames[2].item_id == 103);
}

TEST_CASE("ComputeLayout uses symmetric divider gaps and shares header surplus across columns", "[palette_tooltip]") {
	// Case 1: Left value pushes divider without wide header -> exact 10*k margin on both sides of col_divider_x.
	ItemFactsInput wheat;
	wheat.server_id = 2738;
	wheat.client_id = 3652;
	wheat.name = "wheat";
	wheat.kind = "RAW";
	wheat.flags = ItemFlagFacts { .moveable = false, .block_pathfinder = true, .decays = true };
	wheat.decay = DecaySummary {
		.status = DecayStatus::Transforms,
		.total_duration_seconds = 240,
		.target_ids = { 2739 },
		.terminates_empty = false,
		.source_item_id = 2738,
	};
	const CardLayout wheat_layout = ComputeLayout(BuildItemCardData(wheat), FixedMeasure, 1.0f);
	REQUIRE(wheat_layout.right_sections.size() == 1);
	REQUIRE(wheat_layout.left_divider.has_value());
	// Outer pad == 10, left_divider ends at col_divider_x - 10, right_section starts at col_divider_x + 10.
	CHECK(wheat_layout.col_divider_x - (wheat_layout.left_divider->x + wheat_layout.left_divider->w) == Catch::Approx(wheat_layout.padding));
	CHECK(wheat_layout.right_sections[0].title_x - wheat_layout.col_divider_x == Catch::Approx(wheat_layout.padding));
	CHECK(wheat_layout.right_sections[0].slots[0].slot_rect.x == Catch::Approx(wheat_layout.right_sections[0].title_x));

	// Case 1b: Single-row Properties keeps left divider and Attributes cleanly below single-row right Band 1.
	REQUIRE(wheat_layout.attribute_groups.size() == 1);
	const RectF& wheat_slot = wheat_layout.right_sections[0].slots[0].slot_rect;
	CHECK(wheat_layout.left_divider->y > wheat_slot.y + wheat_slot.h);
	CHECK(wheat_layout.attribute_groups[0].header.y > wheat_layout.left_divider->y);

	BrushFactsInput lava_hole;
	lava_hole.name = "lava hole";
	lava_hole.kind = "Doodad";
	lava_hole.primary_item_id = 388;
	lava_hole.variant_ids = { 388, 389 };
	lava_hole.primary_flags = ItemFlagFacts { .unpassable = true, .moveable = false };
	lava_hole.visual = ItemVisualFacts {
		.has_minimap_color = true,
		.minimap_color = 192,
		.minimap_swatch = RgbColor { 200, 60, 0 },
	};
	const CardLayout lava_layout = ComputeLayout(BuildBrushCardData(lava_hole), FixedMeasure, 1.0f);
	REQUIRE(lava_layout.right_sections.size() == 1);
	REQUIRE(lava_layout.left_divider.has_value());
	REQUIRE(lava_layout.attribute_groups.size() == 1);
	const RectF& lava_slot = lava_layout.right_sections[0].slots[0].slot_rect;
	CHECK(lava_layout.left_divider->y > lava_slot.y + lava_slot.h);
	CHECK(lava_layout.attribute_groups[0].header.y > lava_layout.left_divider->y);

	// Case 2: Wide header distributes surplus evenly instead of dumping it solely to the right edge.
	ItemFactsInput wide = wheat;
	wide.name = "ancient enchanted frostbitten wheat stalk of immense length";
	const CardLayout wide_layout = ComputeLayout(BuildItemCardData(wide), FixedMeasure, 1.0f);
	REQUIRE(wide_layout.right_sections.size() == 1);
	REQUIRE(wide_layout.left_divider.has_value());
	CHECK(wide_layout.width > wheat_layout.width);
	CHECK(wide_layout.col_divider_x > wheat_layout.col_divider_x);
	CHECK(wide_layout.left_divider->w > wheat_layout.left_divider->w);
	const float surplus = wide_layout.width - wheat_layout.width;
	CHECK(wide_layout.col_divider_x - wheat_layout.col_divider_x == Catch::Approx(surplus * 0.5f));
	CHECK(wide_layout.right_sections[0].title_x - wheat_layout.right_sections[0].title_x == Catch::Approx(surplus * 0.5f));
	CHECK(wide_layout.right_sections[0].slots[0].slot_rect.x - wheat_layout.right_sections[0].slots[0].slot_rect.x == Catch::Approx(surplus * 0.5f));
}

TEST_CASE("Mixed-footprint composites never overlap and cropped offsets anchor trimmed quadrants", "[palette_tooltip]") {
	// CodeRabbit regression: at 32 px, packing {3x1, 2x1, 1x2, five 1x1} must produce pairwise disjoint frames.
	BrushFactsInput mixed;
	mixed.name = "mixed composites";
	mixed.kind = "Doodad";
	mixed.primary_item_id = 9001;
	mixed.doodad_composites = {
		DoodadCompositeInput { .alternative_index = 0, .cells = { { 0, 0, 9001 }, { 1, 0, 9002 }, { 2, 0, 9003 } } },
		DoodadCompositeInput { .alternative_index = 1, .cells = { { 0, 0, 9004 }, { 1, 0, 9005 } } },
		DoodadCompositeInput { .alternative_index = 2, .cells = { { 0, 0, 9006 }, { 0, 1, 9007 } } },
		DoodadCompositeInput { .alternative_index = 3, .cells = { { 0, 0, 9008 } } },
		DoodadCompositeInput { .alternative_index = 4, .cells = { { 0, 0, 9009 } } },
		DoodadCompositeInput { .alternative_index = 5, .cells = { { 0, 0, 9010 } } },
		DoodadCompositeInput { .alternative_index = 6, .cells = { { 0, 0, 9011 } } },
		DoodadCompositeInput { .alternative_index = 7, .cells = { { 0, 0, 9012 } } },
	};
	const CardLayout mixed_layout = ComputeLayout(BuildBrushCardData(mixed), FixedMeasure, 1.0f, LayoutOptions { .tile_size = 32.0f });
	REQUIRE(mixed_layout.right_sections.size() == 1);
	const auto& frames = mixed_layout.right_sections[0].group_frames;
	REQUIRE(frames.size() == 8);
	for (size_t i = 0; i < frames.size(); ++i) {
		for (size_t j = i + 1; j < frames.size(); ++j) {
			const bool sep_x = (frames[i].x + frames[i].w <= frames[j].x) || (frames[j].x + frames[j].w <= frames[i].x);
			const bool sep_y = (frames[i].y + frames[i].h <= frames[j].y) || (frames[j].y + frames[j].h <= frames[i].y);
			CHECK((sep_x || sep_y));
		}
	}

	// Cropped top-left quadrant (2x2 with right+bottom trimmed -> span 1x1, trim offset 32,32) must sit 1 tile up-left of a 1x1 anchor at (0,0).
	BrushFactsInput cropped;
	cropped.name = "cropped quadrant";
	cropped.kind = "Doodad";
	cropped.primary_item_id = 919;
	cropped.doodad_composites = {
		DoodadCompositeInput {
			.alternative_index = 0,
			.cells = {
				CompositeCell { .x = 0, .y = 0, .item_id = 919, .span_x = 1, .span_y = 1, .offset_x = 32, .offset_y = 32 },
				CompositeCell { .x = 0, .y = 0, .item_id = 920, .span_x = 1, .span_y = 1, .offset_x = 0, .offset_y = 0 },
			},
		},
	};
	const CardLayout cropped_layout = ComputeLayout(BuildBrushCardData(cropped), FixedMeasure, 1.0f, LayoutOptions { .tile_size = 32.0f });
	REQUIRE(cropped_layout.right_sections.size() == 1);
	REQUIRE(cropped_layout.right_sections[0].slots.size() == 2);
	const RectF& tl = cropped_layout.right_sections[0].slots[0].slot_rect;
	const RectF& br = cropped_layout.right_sections[0].slots[1].slot_rect;
	CHECK(br.x - tl.x == Catch::Approx(tl.w));
	CHECK(br.y - tl.y == Catch::Approx(tl.h));
}

TEST_CASE("HoverDelay uses optional index and ComputePopupOrigin avoids covering pointer with reduced gap", "[palette_tooltip]") {
	HoverDelay delay;
	CHECK_FALSE(delay.HoveredIndex().has_value());
	const Clock::time_point t0 = Clock::now();
	CHECK(delay.Hover(7, t0));
	REQUIRE(delay.HoveredIndex().has_value());
	CHECK(*delay.HoveredIndex() == 7);
	delay.Reset();
	CHECK_FALSE(delay.HoveredIndex().has_value());

	// Exclusive display area (1000x800 -> [0, 1000) x [0, 800)) with 650x500 popup near (349, 400):
	// full 16 px gap overflows right (349+16+650=1015), so it uses the remaining 1 px gap at x=350 (350+650=1000) cleanly without overlapping.
	const auto edge_placed = rme::ui::tooltip::ComputePopupOrigin(650, 500, 349, 400, 0, 0, 1000, 800, 16);
	CHECK(edge_placed.x == 350);
	CHECK(edge_placed.x + 650 <= 1000);
	const bool covers_edge_pointer = (349 >= edge_placed.x && 349 < edge_placed.x + 650 && 400 >= edge_placed.y && 400 < edge_placed.y + 500);
	CHECK_FALSE(covers_edge_pointer);
}
