// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/ui_tile_animation.h"

using rme::ui::animation::FrameCacheKey;
using rme::ui::animation::kMinRepaintDelayMs;
using rme::ui::animation::kOutfitFrameLimit;
using rme::ui::animation::Mode;
using rme::ui::animation::ModeFromSetting;
using rme::ui::animation::NextFrameDelayMs;
using rme::ui::animation::OutfitCacheKey;
using rme::ui::animation::OutfitFrameToken;
using rme::ui::animation::kTextureCacheBase;
using rme::ui::animation::kTextureCacheMax;
using rme::ui::animation::TextureCacheLimit;

TEST_CASE("the texture cache makes room for every animated frame", "[ui_animation]") {
	CHECK(TextureCacheLimit(0) == kTextureCacheBase);
	CHECK(TextureCacheLimit(300 * 4) == kTextureCacheBase + 1200);
	// The ceiling bounds the textures one view holds.
	CHECK(TextureCacheLimit(100000) == kTextureCacheMax);
}

TEST_CASE("the stored setting picks the animation mode", "[ui_animation]") {
	CHECK(ModeFromSetting(0) == Mode::Off);
	CHECK(ModeFromSetting(1) == Mode::OnHover);
	CHECK(ModeFromSetting(2) == Mode::Always);
	// An unknown value falls back to the default.
	CHECK(ModeFromSetting(-1) == Mode::OnHover);
	CHECK(ModeFromSetting(7) == Mode::OnHover);
}

TEST_CASE("body and mount frames pack into one frame token", "[ui_animation]") {
	CHECK(OutfitFrameToken(0, 0) == 0);
	CHECK(OutfitFrameToken(3, 0) == 3);
	CHECK(OutfitFrameToken(0, 1) == (1 << 7));
	CHECK(OutfitFrameToken(5, 2) != OutfitFrameToken(2, 5));
	CHECK(OutfitFrameToken(kOutfitFrameLimit - 1, kOutfitFrameLimit - 1) == 0x3FFF);
	// A frame that does not fit is refused, so it never shares a key with another.
	CHECK_FALSE(OutfitFrameToken(kOutfitFrameLimit, 0).has_value());
	CHECK_FALSE(OutfitFrameToken(0, kOutfitFrameLimit).has_value());
	CHECK_FALSE(OutfitFrameToken(-1, 0).has_value());
}

TEST_CASE("each outfit look has its own tagged cache key", "[ui_animation]") {
	constexpr uint64_t plain = OutfitCacheKey({ 128, 78, 69, 58, 76, 0, 0 });
	constexpr uint64_t addons = OutfitCacheKey({ 128, 78, 69, 58, 76, 3, 0 });
	constexpr uint64_t mounted = OutfitCacheKey({ 128, 78, 69, 58, 76, 0, 368 });
	constexpr uint64_t free_bits = 0x7FFFULL << 48; // frame bits and the item tag

	CHECK(plain == OutfitCacheKey({ 128, 78, 69, 58, 76, 0, 0 }));
	CHECK(plain != addons);
	CHECK(plain != mounted);
	CHECK((plain & (1ULL << 63)) != 0);
	CHECK((plain & free_bits) == 0);
	CHECK((FrameCacheKey(plain, 9) & (1ULL << 63)) != 0);
}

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
