// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/sprite_fit.h"

using rme::ui::CenteredOffset;
using rme::ui::FitSpriteInSlot;

TEST_CASE("a square sprite fills a square slot", "[sprite_fit]") {
	const auto box = FitSpriteInSlot(32, 32, 10.0f, 20.0f, 64.0f, 64.0f);
	CHECK(box.x == 10.0f);
	CHECK(box.y == 20.0f);
	CHECK(box.width == 64.0f);
	CHECK(box.height == 64.0f);
}

TEST_CASE("a 2x1 sprite keeps its aspect ratio and is centred vertically", "[sprite_fit]") {
	const auto box = FitSpriteInSlot(64, 32, 0.0f, 0.0f, 32.0f, 32.0f);
	CHECK(box.width == 32.0f);
	CHECK(box.height == 16.0f);
	CHECK(box.x == 0.0f);
	CHECK(box.y == 8.0f);
}

TEST_CASE("a 1x2 sprite keeps its aspect ratio and is centred horizontally", "[sprite_fit]") {
	const auto box = FitSpriteInSlot(32, 64, 100.0f, 0.0f, 32.0f, 32.0f);
	CHECK(box.width == 16.0f);
	CHECK(box.height == 32.0f);
	CHECK(box.x == 108.0f);
	CHECK(box.y == 0.0f);
}

TEST_CASE("an oversized sprite is scaled down into a wide slot", "[sprite_fit]") {
	const auto box = FitSpriteInSlot(128, 128, 0.0f, 0.0f, 64.0f, 32.0f);
	CHECK(box.width == 32.0f);
	CHECK(box.height == 32.0f);
	CHECK(box.x == 16.0f);
	CHECK(box.y == 0.0f);
}

TEST_CASE("nothing is drawn for an empty sprite or slot", "[sprite_fit]") {
	CHECK(FitSpriteInSlot(0, 32, 0.0f, 0.0f, 32.0f, 32.0f).empty());
	CHECK(FitSpriteInSlot(32, 32, 0.0f, 0.0f, 0.0f, 32.0f).empty());
}

TEST_CASE("content is centred in a square icon canvas", "[sprite_fit]") {
	CHECK(CenteredOffset(64, 64) == 0);
	CHECK(CenteredOffset(32, 64) == 16);
	CHECK(CenteredOffset(31, 64) == 16);
	CHECK(CenteredOffset(80, 64) == 0);
}
