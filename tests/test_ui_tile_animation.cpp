// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/ui_tile_animation.h"

using rme::ui::animation::Filtering;
using rme::ui::animation::FilteringFromSetting;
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

	using rme::ui::animation::OutfitTargetFramesFit;
	CHECK(OutfitTargetFramesFit(kOutfitFrameLimit, kOutfitFrameLimit));
	CHECK_FALSE(OutfitTargetFramesFit(kOutfitFrameLimit + 1, 0));
	CHECK_FALSE(OutfitTargetFramesFit(1, kOutfitFrameLimit + 1));
	CHECK_FALSE(OutfitTargetFramesFit(-1, 0));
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

	// 32-bit item IDs shifted << 10 (bits 10..41) also stay clear of bits 48..62.
	constexpr uint64_t high_item_key = (1ULL << 62) | (uint64_t { 100000 } << 10) | 7ULL;
	CHECK((FrameCacheKey(high_item_key, 5) & (1ULL << 62)) != 0);
	CHECK((FrameCacheKey(high_item_key, 5) & 0x0000'FFFF'FFFF'FFFFULL) == (high_item_key & 0x0000'FFFF'FFFF'FFFFULL));
}

TEST_CASE("the stored setting picks the UI sprite filtering mode", "[ui_animation]") {
	CHECK(FilteringFromSetting(0) == Filtering::Nearest);
	CHECK(FilteringFromSetting(1) == Filtering::Smooth);
	// Unknown values fall back to crisp pixel-art Nearest filtering.
	CHECK(FilteringFromSetting(-1) == Filtering::Nearest);
	CHECK(FilteringFromSetting(99) == Filtering::Nearest);
}

TEST_CASE("creature UI animation resolves walking, idle, and animateAlways matching OTClient", "[ui_animation]") {
	using rme::ui::animation::CreatureAnimationDelayMs;
	using rme::ui::animation::CreatureAnimationFrame;
	using rme::ui::animation::CreatureAnimationSpec;
	using rme::ui::animation::CreatureAnimationStepMs;
	using rme::ui::animation::CreatureWalkStepMs;
	using rme::ui::animation::kCreatureWalkStepMultiMs;
	using rme::ui::animation::kCreatureWalkStepSlowMs;

	CHECK(CreatureWalkStepMs(1) == 0);
	CHECK(CreatureWalkStepMs(2) == kCreatureWalkStepSlowMs);
	CHECK(CreatureWalkStepMs(8) == kCreatureWalkStepMultiMs);

	// 1. Static 1-frame sprite stays on frame 0 with no repaint timer.
	const CreatureAnimationSpec static_spec { .frames = 1 };
	CHECK(CreatureAnimationStepMs(static_spec) == 0);
	CHECK(CreatureAnimationFrame(static_spec, 1234) == 0);
	CHECK(CreatureAnimationDelayMs(static_spec, 1234) == 0);

	// 2. Classic pre-10.50 3-frame walk skips standing frame 0 (cycles 1 <-> 2 every 205 ms).
	const CreatureAnimationSpec classic_walk { .frames = 3 };
	CHECK(CreatureAnimationStepMs(classic_walk) == 205);
	CHECK(CreatureAnimationFrame(classic_walk, -50) == 1);
	CHECK(CreatureAnimationFrame(classic_walk, 0) == 1);
	CHECK(CreatureAnimationFrame(classic_walk, 204) == 1);
	CHECK(CreatureAnimationFrame(classic_walk, 205) == 2);
	CHECK(CreatureAnimationFrame(classic_walk, 409) == 2);
	CHECK(CreatureAnimationFrame(classic_walk, 410) == 1);
	CHECK(CreatureAnimationDelayMs(classic_walk, 100) == 105);

	// 3. Classic 2-frame outfit alternates 0 <-> 1 every 205 ms.
	const CreatureAnimationSpec two_frame_walk { .frames = 2 };
	CHECK(CreatureAnimationStepMs(two_frame_walk) == 205);
	CHECK(CreatureAnimationFrame(two_frame_walk, 0) == 0);
	CHECK(CreatureAnimationFrame(two_frame_walk, 205) == 1);

	// 4. Separate walking_group (10.57+) cycles 0..frames-1 at 80 ms (>2) or 205 ms (<=2).
	const CreatureAnimationSpec walking_8 {
		.frames = 8,
		.using_walking_group = true,
		.animate_always = true,
		.has_explicit_durations = true,
		.idle_frame = 5,
		.idle_step_ms = 300,
	};
	CHECK(CreatureAnimationStepMs(walking_8) == 80);
	CHECK(CreatureAnimationFrame(walking_8, 0) == 0);
	CHECK(CreatureAnimationFrame(walking_8, 80) == 1);
	CHECK(CreatureAnimationFrame(walking_8, 560) == 7);
	CHECK(CreatureAnimationFrame(walking_8, 640) == 0);
	CHECK(CreatureAnimationDelayMs(walking_8, 80) == 80);

	const CreatureAnimationSpec walking_2 { .frames = 2, .using_walking_group = true };
	CHECK(CreatureAnimationStepMs(walking_2) == 205);
	CHECK(CreatureAnimationFrame(walking_2, 205) == 1);

	// 5. Explicit multi-frame Idle durations preserve .dat timing and frame.
	const CreatureAnimationSpec idle_explicit {
		.frames = 4,
		.using_walking_group = false,
		.animate_always = false,
		.has_explicit_durations = true,
		.idle_frame = 2,
		.idle_step_ms = 250,
	};
	CHECK(CreatureAnimationStepMs(idle_explicit) == 250);
	CHECK(CreatureAnimationFrame(idle_explicit, 100) == 2);
	CHECK(CreatureAnimationDelayMs(idle_explicit, 100) == 150);

	// 6. AnimateAlways without explicit durations uses round(1000 / frames) across all frames.
	const CreatureAnimationSpec animate_always_3 { .frames = 3, .animate_always = true };
	CHECK(CreatureAnimationStepMs(animate_always_3) == 333);
	CHECK(CreatureAnimationFrame(animate_always_3, 0) == 0);
	CHECK(CreatureAnimationFrame(animate_always_3, 333) == 1);
	CHECK(CreatureAnimationFrame(animate_always_3, 666) == 2);
}
