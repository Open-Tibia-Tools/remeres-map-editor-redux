// SPDX-License-Identifier: MIT
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "rendering/ui/tooltip_layout.h"

using namespace rme::rendering;

TEST_CASE("Map tooltip slot geometry scales header and container slots consistently", "[tooltip_layout]") {
	const auto g32 = ComputeMapTooltipSlotGeometry(32.0f, 8.0f, true);
	CHECK(g32.slotSize == Catch::Approx(32.0f));
	CHECK(g32.pitch == Catch::Approx(34.0f));
	CHECK(g32.interiorSize == Catch::Approx(30.0f));
	CHECK(g32.bevelMax == Catch::Approx(31.5f));
	CHECK(g32.halfSlot == Catch::Approx(16.0f));
	CHECK(g32.countTextX == Catch::Approx(31.0f));
	CHECK(g32.headerHeight == Catch::Approx(48.0f));
	CHECK(g32.headerSlotY == Catch::Approx(8.0f));
	CHECK(g32.subtitleTwoLineY + 10.0f <= g32.headerHeight);

	// Compact 24 px keeps scaled 2-line header text comfortably inside the band.
	const auto g24 = ComputeMapTooltipSlotGeometry(24.0f, 8.0f, true);
	CHECK(g24.slotSize == Catch::Approx(24.0f));
	CHECK(g24.pitch == Catch::Approx(26.0f));
	CHECK(g24.headerBandHeight >= 28.0f * g24.tileScale);
	CHECK(g24.subtitleTwoLineY + g24.subtitleFontSize <= g24.headerHeight);

	// Larger 48 / 64 / 96 px scales grow fonts proportionally and keep header text centered.
	for (const float sz : { 48.0f, 64.0f, 96.0f }) {
		const auto g = ComputeMapTooltipSlotGeometry(sz, 8.0f, true);
		CHECK(g.slotSize == Catch::Approx(sz));
		CHECK(g.pitch == Catch::Approx(sz + 2.0f));
		CHECK(g.interiorSize == Catch::Approx(sz - 2.0f));
		CHECK(g.halfSlot == Catch::Approx(sz * 0.5f));
		CHECK(g.headerHeight == Catch::Approx(sz + 16.0f));
		CHECK(g.tileScale == Catch::Approx(sz / 32.0f));
		CHECK(g.titleFontSize == Catch::Approx(12.0f * (sz / 32.0f)));
		CHECK(g.bodyFontSize == Catch::Approx(11.0f * (sz / 32.0f)));
		CHECK(g.titleTwoLineY > 8.0f);
		CHECK(g.subtitleTwoLineY + g.subtitleFontSize < g.headerHeight);
	}
}

TEST_CASE("Map tooltip width and culling margins expand safely for large slots", "[tooltip_layout]") {
	// Long header next to 96px slot is never clipped by 260px maxWidth.
	const float w96 = ComputeMapTooltipWidth(160.0f, 260.0f, 160.0f, 340.0f, 160.0f, 0.0f);
	CHECK(w96 == Catch::Approx(340.0f));

	// Normal body fields remain bounded by maxWidth when header and grid are narrower.
	const float wNormal = ComputeMapTooltipWidth(160.0f, 260.0f, 160.0f, 180.0f, 240.0f, 0.0f);
	CHECK(wNormal == Catch::Approx(240.0f));

	// Symmetric left/right and bottom culling margins accommodate 5-column 96px containers.
	const auto m32 = ComputeMapTooltipCullingMargins(32.0f);
	CHECK(m32.horizontal >= 150.0f);
	CHECK(m32.bottom >= 300.0f);

	const auto m96 = ComputeMapTooltipCullingMargins(96.0f);
	const float containerHalfWidth96 = (5.0f * 98.0f + 16.0f) * 0.5f;
	CHECK(m96.horizontal >= containerHalfWidth96);
	CHECK(m96.bottom >= 7.0f * 98.0f + 96.0f);
}
