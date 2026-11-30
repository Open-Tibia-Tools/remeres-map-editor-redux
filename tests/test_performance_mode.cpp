#include <catch2/catch_test_macros.hpp>

#include "rendering/core/performance_mode.h"

using namespace rme::rendering;

TEST_CASE("Performance modes map to their render trade-offs", "[performance_mode]") {
	const PerformanceProfile standard = ProfileFor(PerformanceMode::Standard);
	CHECK_FALSE(standard.pace_animation_repaints);
	CHECK(standard.max_animated_zoom == kAnimationLodZoom);

	const PerformanceProfile balanced = ProfileFor(PerformanceMode::Balanced);
	CHECK(balanced.pace_animation_repaints);
	CHECK(balanced.max_animated_zoom == kAnimationLodZoom);

	const PerformanceProfile saver = ProfileFor(PerformanceMode::PowerSaver);
	CHECK(saver.pace_animation_repaints);
	CHECK(saver.max_animated_zoom == kPowerSaverMaxAnimatedZoom);
}

TEST_CASE("Stored performance mode values are validated", "[performance_mode]") {
	CHECK(PerformanceModeFromSetting(0) == PerformanceMode::Standard);
	CHECK(PerformanceModeFromSetting(1) == PerformanceMode::Balanced);
	CHECK(PerformanceModeFromSetting(2) == PerformanceMode::PowerSaver);
	CHECK(PerformanceModeFromSetting(-1) == kDefaultPerformanceMode);
	CHECK(PerformanceModeFromSetting(3) == kDefaultPerformanceMode);
}

TEST_CASE("Animations follow the editor LOD and the power saver zoom limit", "[performance_mode]") {
	const PerformanceProfile balanced = ProfileFor(PerformanceMode::Balanced);
	CHECK(AnimatesAtZoom(balanced, 1.0));
	CHECK(AnimatesAtZoom(balanced, 4.0));
	CHECK(AnimatesAtZoom(balanced, 9.99));
	CHECK_FALSE(AnimatesAtZoom(balanced, 10.0)); // the existing 10% LOD is unchanged

	const PerformanceProfile saver = ProfileFor(PerformanceMode::PowerSaver);
	CHECK(AnimatesAtZoom(saver, 0.5));
	CHECK(AnimatesAtZoom(saver, 4.0)); // 25% still animates
	CHECK_FALSE(AnimatesAtZoom(saver, 4.01)); // below 25% it stops
	CHECK_FALSE(AnimatesAtZoom(saver, 6.0));
}
