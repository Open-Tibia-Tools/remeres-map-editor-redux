// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/ui_tile_animation.h"

using rme::ui::animation::FrameCacheKey;
using rme::ui::animation::kMinRepaintDelayMs;
using rme::ui::animation::NextFrameDelayMs;

TEST_CASE("a view repaints at the next frame boundary", "[ui_animation]") {
	CHECK(NextFrameDelayMs(0, 500) == 500);
	CHECK(NextFrameDelayMs(120, 500) == 380);
	CHECK(NextFrameDelayMs(1499, 500) == kMinRepaintDelayMs);
	CHECK(NextFrameDelayMs(1500, 500) == 500);
	CHECK(NextFrameDelayMs(5, 10) == kMinRepaintDelayMs);
}

TEST_CASE("a sprite without a step never asks for a repaint", "[ui_animation]") {
	CHECK(NextFrameDelayMs(1234, 0) == 0);
	CHECK(NextFrameDelayMs(1234, -5) == 0);
}

TEST_CASE("each frame gets its own texture cache key", "[ui_animation]") {
	constexpr uint64_t pointer_key = 0x00007FF6'1234'5678ULL;
	constexpr uint64_t item_key = (1ULL << 62) | 0x3FF'FFFFULL;

	CHECK(FrameCacheKey(pointer_key, 0) == pointer_key);
	CHECK(FrameCacheKey(pointer_key, -1) == pointer_key);
	CHECK(FrameCacheKey(pointer_key, 1) != pointer_key);
	CHECK(FrameCacheKey(pointer_key, 1) != FrameCacheKey(pointer_key, 2));
	// The frame bits never touch the key's own bits or the item tag.
	CHECK((FrameCacheKey(pointer_key, 7) & 0x0000'FFFF'FFFF'FFFFULL) == pointer_key);
	CHECK((FrameCacheKey(item_key, 3) & (1ULL << 62)) != 0);
	CHECK((FrameCacheKey(item_key, 3) & 0x0000'FFFF'FFFF'FFFFULL) == (item_key & 0x0000'FFFF'FFFF'FFFFULL));
}
