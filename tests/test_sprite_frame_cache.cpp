// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "ui/icons/sprite_frame_cache.h"

#include <memory>

using rme::ui::SpriteFrame;
using rme::ui::SpriteFrameCache;

namespace {

	SpriteFrame Frame(int width, int height, uint8_t fill = 0x7F) {
		SpriteFrame frame;
		frame.width = width;
		frame.height = height;
		frame.rgba = std::make_unique<uint8_t[]>(static_cast<size_t>(width) * height * 4);
		for (size_t i = 0; i < static_cast<size_t>(width) * height * 4; ++i) {
			frame.rgba[i] = fill;
		}
		frame.visible = true;
		return frame;
	}

	constexpr size_t kFrame32 = 32 * 32 * 4;

} // namespace

TEST_CASE("a stored frame is found again by its key", "[sprite_frame_cache]") {
	SpriteFrameCache cache(10 * kFrame32);
	CHECK(cache.Find(1) == nullptr);

	cache.Insert(1, Frame(32, 32, 0x11));
	const SpriteFrame* found = cache.Find(1);
	REQUIRE(found != nullptr);
	CHECK(found->width == 32);
	CHECK(found->rgba[0] == 0x11);
	CHECK(cache.Bytes() == kFrame32);
}

TEST_CASE("frames over the budget go least recently used first", "[sprite_frame_cache]") {
	SpriteFrameCache cache(2 * kFrame32);
	cache.Insert(1, Frame(32, 32));
	cache.Insert(2, Frame(32, 32));
	// Using 1 makes 2 the oldest.
	CHECK(cache.Find(1) != nullptr);
	cache.Insert(3, Frame(32, 32));

	CHECK(cache.Find(2) == nullptr);
	CHECK(cache.Find(1) != nullptr);
	CHECK(cache.Find(3) != nullptr);
	CHECK(cache.Bytes() == 2 * kFrame32);
}

TEST_CASE("a frame bigger than the budget is still kept on its own", "[sprite_frame_cache]") {
	SpriteFrameCache cache(kFrame32);
	cache.Insert(1, Frame(32, 32));
	const SpriteFrame& big = cache.Insert(2, Frame(64, 64));

	CHECK(big.width == 64);
	CHECK(cache.Size() == 1);
	CHECK(cache.Find(2) != nullptr);
}

TEST_CASE("a failed frame is cached empty and costs no bytes", "[sprite_frame_cache]") {
	SpriteFrameCache cache(kFrame32);
	const SpriteFrame& empty = cache.Insert(7, {});
	CHECK_FALSE(empty);
	CHECK(cache.Find(7) != nullptr);
	CHECK(cache.Bytes() == 0);
}

TEST_CASE("storing under a used key replaces the frame", "[sprite_frame_cache]") {
	SpriteFrameCache cache(10 * kFrame32);
	cache.Insert(1, Frame(32, 32, 0x01));
	cache.Insert(1, Frame(64, 32, 0x02));

	const SpriteFrame* found = cache.Find(1);
	REQUIRE(found != nullptr);
	CHECK(found->width == 64);
	CHECK(found->rgba[0] == 0x02);
	CHECK(cache.Size() == 1);
	CHECK(cache.Bytes() == 64 * 32 * 4);

	cache.Clear();
	CHECK(cache.Size() == 0);
	CHECK(cache.Bytes() == 0);
}
