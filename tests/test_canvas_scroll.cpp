// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/canvas_scroll.h"

using rme::ui::scroll::AfterWheel;
using rme::ui::scroll::Clamp;
using rme::ui::scroll::HoverNeedsResync;
using rme::ui::scroll::State;

TEST_CASE("the scroll offset stays inside the content", "[canvas_scroll]") {
	CHECK(Clamp(-10, 1000, 300) == 0);
	CHECK(Clamp(500, 1000, 300) == 500);
	CHECK(Clamp(900, 1000, 300) == 700);
	// Content that fits the view never scrolls.
	CHECK(Clamp(50, 200, 300) == 0);
}

TEST_CASE("a wheel notch moves one step and stops at the ends", "[canvas_scroll]") {
	CHECK(AfterWheel(100, -120, 40, 1000, 300) == 140);
	CHECK(AfterWheel(100, 240, 40, 1000, 300) == 20);
	CHECK(AfterWheel(20, 240, 40, 1000, 300) == 0);
	CHECK(AfterWheel(690, -120, 40, 1000, 300) == 700);
}

// CodeRabbit on #1183: after a wheel scroll the grids kept the hover index of the
// cell that had moved away, so the wrong cell stayed highlighted and animated.
TEST_CASE("content moving under a still pointer asks for a new hit test", "[canvas_scroll]") {
	const State before { 100, 1000 };
	CHECK(HoverNeedsResync(before, State { 140, 1000 }, true, false));
	// The view's content changed height (new filter, new layout) at the same offset.
	CHECK(HoverNeedsResync(before, State { 100, 1400 }, true, false));
}

// CodeRabbit on #1183: a width-only resize relaid the container slots at the same
// offset and height, so the hovered slot and its tooltip kept the old item.
TEST_CASE("a width-only resize asks for a new hit test", "[canvas_scroll]") {
	const State before { 100, 1000, 400 };
	CHECK(HoverNeedsResync(before, State { 100, 1000, 520 }, true, false));
	CHECK_FALSE(HoverNeedsResync(before, State { 100, 1000, 520 }, false, false));
}

TEST_CASE("no new hit test when nothing moved, the pointer is away or one runs", "[canvas_scroll]") {
	const State before { 100, 1000 };
	CHECK_FALSE(HoverNeedsResync(before, before, true, false));
	CHECK_FALSE(HoverNeedsResync(before, State { 140, 1000 }, false, false));
	CHECK_FALSE(HoverNeedsResync(before, State { 140, 1000 }, true, true));
}
