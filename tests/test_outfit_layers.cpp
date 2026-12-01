// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "ui/icons/outfit_layers.h"

#include <array>

using namespace rme::ui::outfit;

TEST_CASE("the base outfit is always worn, addons follow the bitmask", "[outfit_layers]") {
	CHECK(WearsAddon(0, 0));
	CHECK_FALSE(WearsAddon(0, 1));
	CHECK_FALSE(WearsAddon(0, 2));
	// lookAddon 1 = first addon, 2 = second, 3 = both.
	CHECK(WearsAddon(1, 1));
	CHECK_FALSE(WearsAddon(1, 2));
	CHECK_FALSE(WearsAddon(2, 1));
	CHECK(WearsAddon(2, 2));
	CHECK(WearsAddon(3, 1));
	CHECK(WearsAddon(3, 2));
}

TEST_CASE("addon patterns outside the bitmask are never worn", "[outfit_layers]") {
	CHECK_FALSE(WearsAddon(-1, -1));
	CHECK_FALSE(WearsAddon(-1, 32));
	CHECK(WearsAddon(1 << 30, 31));
}

TEST_CASE("a frame the sprite does not have falls back to the still pose", "[outfit_layers]") {
	CHECK(ClampFrame(4, 2) == 2);
	CHECK(ClampFrame(4, 4) == 0);
	CHECK(ClampFrame(4, -1) == 0);
	CHECK(ClampFrame(1, 0) == 0);
}

TEST_CASE("colour masks are coloured through the template and not drawn", "[outfit_layers]") {
	// One layer: a plain sprite, drawn as is.
	CHECK_FALSE(UsesColourTemplate(1, false));
	CHECK(IsDrawnLayer(1, 0, false));
	// Two layers: the body and its mask.
	CHECK(UsesColourTemplate(2, false));
	CHECK(IsDrawnLayer(2, 0, false));
	CHECK_FALSE(IsDrawnLayer(2, 1, false));
	// Four layers: two bodies (0, 2) and their masks (1, 3).
	CHECK(UsesColourTemplate(4, false));
	CHECK(IsDrawnLayer(4, 0, false));
	CHECK_FALSE(IsDrawnLayer(4, 1, false));
	CHECK(IsDrawnLayer(4, 2, false));
	CHECK_FALSE(IsDrawnLayer(4, 3, false));
}

TEST_CASE("a mount draws only its coloured first layer", "[outfit_layers]") {
	CHECK(UsesColourTemplate(3, true));
	CHECK_FALSE(UsesColourTemplate(3, false));
	CHECK(IsDrawnLayer(3, 0, true));
	CHECK_FALSE(IsDrawnLayer(3, 1, true));
	CHECK_FALSE(IsDrawnLayer(4, 2, true));
	CHECK_FALSE(UsesColourTemplate(1, true));
	CHECK(IsDrawnLayer(1, 0, true));
}

TEST_CASE("sprite parts stack from the far end", "[outfit_layers]") {
	const std::array<int, 2> columns { 32, 32 };
	// A 2x1 sprite: part 0 is the right half, part 1 the left.
	CHECK(PartOffset(columns, 0) == 32);
	CHECK(PartOffset(columns, 1) == 0);

	const std::array<int, 3> uneven { 10, 20, 30 };
	CHECK(PartOffset(uneven, 0) == 50);
	CHECK(PartOffset(uneven, 1) == 30);
	CHECK(PartOffset(uneven, 2) == 0);
}

TEST_CASE("the frame bounds cover the body and a shifted mount", "[outfit_layers]") {
	Bounds bounds;
	bounds.Include(32, 32, 0, 0);
	CHECK(bounds.Width() == 32);
	CHECK(bounds.Height() == 32);

	// A 64x64 mount drawn 8 pixels up and left of the body.
	bounds.Include(64, 64, -8, -8);
	CHECK(bounds.min_x == -8);
	CHECK(bounds.min_y == -8);
	CHECK(bounds.Width() == 64);
	CHECK(bounds.Height() == 64);

	// A wider addon pattern grows the box to the right only.
	bounds.Include(96, 32, 0, 0);
	CHECK(bounds.Width() == 104);
	CHECK(bounds.Height() == 64);
}

TEST_CASE("outfit RGBA byte size rejects zero, negative, and oversized bounds", "[outfit_layers]") {
	CHECK(ValidOutfitRgbaBytes(64, 64) == 64u * 64u * 4u);
	CHECK(ValidOutfitRgbaBytes(kMaxSpriteIconDimension, kMaxSpriteIconDimension)
		== static_cast<size_t>(kMaxSpriteIconDimension) * kMaxSpriteIconDimension * 4u);
	CHECK_FALSE(ValidOutfitRgbaBytes(0, 32).has_value());
	CHECK_FALSE(ValidOutfitRgbaBytes(32, -1).has_value());
	CHECK_FALSE(ValidOutfitRgbaBytes(kMaxSpriteIconDimension + 1, 32).has_value());
	CHECK_FALSE(ValidOutfitRgbaBytes(65567, 65567).has_value());
}
