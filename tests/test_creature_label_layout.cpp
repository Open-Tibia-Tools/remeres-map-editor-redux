#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "rendering/drawers/entities/creature_label_layout.h"

#include <array>

using namespace rme::rendering;
using Catch::Matchers::WithinAbs;

TEST_CASE("OTClient creature name and health bar anchor matches displacement and zoom", "[creature_label_layout]")
{
	const auto layout = ComputeCreatureNameBarLayout(
		/*tile_screen_x=*/100.0f,
		/*tile_screen_y=*/200.0f,
		/*inv_zoom=*/1.0f,
		/*displacement_x=*/8,
		/*displacement_y=*/8,
		/*text_height=*/10.0f,
		/*elevation_offset=*/0.0f
	);

	// OTClient formula: anchor_x = 100 + (16 - 8) * 1.0 = 108, anchor_y = 200 + (-8 - 2) * 1.0 = 190
	REQUIRE_THAT(layout.anchor_x, WithinAbs(108.0f, 0.01f));
	REQUIRE_THAT(layout.bar_background.x, WithinAbs(std::round(108.0f - 15.5f), 0.01f));
	REQUIRE_THAT(layout.bar_background.y, WithinAbs(190.0f, 0.01f));
	REQUIRE_THAT(layout.bar_background.w, WithinAbs(31.0f, 0.01f));
	REQUIRE_THAT(layout.bar_background.h, WithinAbs(4.0f, 0.01f));

	REQUIRE_THAT(layout.health_fill.x, WithinAbs(layout.bar_background.x + 1.0f, 0.01f));
	REQUIRE_THAT(layout.health_fill.y, WithinAbs(layout.bar_background.y + 1.0f, 0.01f));
	REQUIRE_THAT(layout.health_fill.w, WithinAbs(29.0f, 0.01f));
	REQUIRE_THAT(layout.health_fill.h, WithinAbs(2.0f, 0.01f));

	REQUIRE_THAT(layout.name_bottom_y, WithinAbs(layout.bar_background.y - 2.0f, 0.01f));
}

TEST_CASE("Tall font pushes bar down to preserve minNameBarSpacing of 2px", "[creature_label_layout]")
{
	const auto layout = ComputeCreatureNameBarLayout(
		0.0f, 100.0f, 1.0f, 0, 0,
		/*text_height=*/14.0f,
		/*elevation_offset=*/0.0f
	);

	// anchor_y = 98, text_top = 86, text_bottom = 100 -> bar_y pushed to 102
	REQUIRE_THAT(layout.bar_background.y, WithinAbs(102.0f, 0.01f));
	REQUIRE_THAT(layout.name_bottom_y, WithinAbs(100.0f, 0.01f));
}

TEST_CASE("OTClient zoomed displacement scales uniformly with inv_zoom and elevation", "[creature_label_layout]")
{
	const auto layout = ComputeCreatureNameBarLayout(
		320.0f, 240.0f,
		/*inv_zoom=*/2.0f,
		/*displacement_x=*/4,
		/*displacement_y=*/6,
		/*text_height=*/10.0f,
		/*elevation_offset=*/8.0f
	);

	// raw_anchor_x = 320 + (16 - 4) * 2 = 344
	// raw_anchor_y = 240 + (-6 - 2 - 8) * 2 = 208
	REQUIRE_THAT(layout.anchor_x, WithinAbs(344.0f, 0.01f));
	REQUIRE_THAT(layout.bar_background.y, WithinAbs(208.0f, 0.01f));
}

TEST_CASE("Classic OTClient colors match #00BC00 and black outline", "[creature_label_layout]")
{
	REQUIRE(CreatureLabelPalette::kGreen.r == 0x00);
	REQUIRE(CreatureLabelPalette::kGreen.g == 0xBC);
	REQUIRE(CreatureLabelPalette::kGreen.b == 0x00);
	REQUIRE(CreatureLabelPalette::kGreen.a == 0xFF);
	REQUIRE(CreatureLabelPalette::kBlack.r == 0x00);
	REQUIRE(CreatureLabelPalette::kBlack.g == 0x00);
	REQUIRE(CreatureLabelPalette::kBlack.b == 0x00);
	REQUIRE(CreatureLabelPalette::kBlack.a == 0xFF);
	REQUIRE(CreatureLabelConstants::kOutlineOffsets.size() == 8);
}

TEST_CASE("Spawn timer layout, visibility, and formatting", "[creature_label_layout]")
{
	const auto timer = ComputeCreatureTimerLayout(64.0f, 128.0f, 1.5f);
	REQUIRE_THAT(timer.right_x, WithinAbs(std::round(64.0f + 48.0f - 2.0f), 0.01f));
	REQUIRE_THAT(timer.bottom_y, WithinAbs(std::round(128.0f + 48.0f - 2.0f), 0.01f));

	REQUIRE(ShouldDisplayCreatureTimer(/*is_npc=*/false, 60));
	REQUIRE_FALSE(ShouldDisplayCreatureTimer(/*is_npc=*/false, 0));
	REQUIRE_FALSE(ShouldDisplayCreatureTimer(/*is_npc=*/false, -5));
	REQUIRE_FALSE(ShouldDisplayCreatureTimer(/*is_npc=*/true, 60));

	std::array<char, 16> buf {};
	REQUIRE(FormatSpawnTimerInto(buf, 120) == "120s");
	REQUIRE(FormatSpawnTimerInto(buf, 0).empty());
}
