// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/rgba_blend.h"

#include <array>
#include <cstdint>

using rme::ui::BlendImageOver;
using rme::ui::BlendPixelOver;

namespace {
	using Pixel = std::array<uint8_t, 4>;

	Pixel Over(Pixel dst, const Pixel& src) {
		BlendPixelOver(dst, src);
		return dst;
	}
}

TEST_CASE("a half-transparent pixel over nothing keeps its colour", "[rgba_blend]") {
	CHECK(Over({ 0, 0, 0, 0 }, { 255, 0, 0, 128 }) == Pixel { 255, 0, 0, 128 });
}

TEST_CASE("transparent and opaque sources take the fast paths", "[rgba_blend]") {
	CHECK(Over({ 10, 20, 30, 200 }, { 255, 255, 255, 0 }) == Pixel { 10, 20, 30, 200 });
	CHECK(Over({ 10, 20, 30, 200 }, { 1, 2, 3, 255 }) == Pixel { 1, 2, 3, 255 });
}

TEST_CASE("two half-transparent pixels add up their coverage", "[rgba_blend]") {
	const Pixel out = Over({ 0, 0, 255, 128 }, { 255, 0, 0, 128 });
	// 128 + 128 * 127 / 255 = 191.75
	CHECK(out[3] == 192);
	// Red weighs 128, blue 63.75 of the 191.75: about 170 and 85.
	CHECK(out[0] >= 169);
	CHECK(out[0] <= 171);
	CHECK(out[1] == 0);
	CHECK(out[2] >= 84);
	CHECK(out[2] <= 86);
}

TEST_CASE("an image is clipped to the destination", "[rgba_blend]") {
	std::array<uint8_t, 2 * 2 * 4> dst {};
	const std::array<uint8_t, 2 * 2 * 4> src {
		1, 1, 1, 255, 2, 2, 2, 255,
		3, 3, 3, 255, 4, 4, 4, 255,
	};
	// Placed one pixel right and down: only its top-left pixel lands.
	BlendImageOver(dst, 2, 2, src, 2, 2, 1, 1);
	CHECK(dst[(1 * 2 + 1) * 4] == 1);
	CHECK(dst[0] == 0);
	CHECK(dst[3] == 0);
}
