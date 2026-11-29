#include "ui/theme_recolor.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

namespace {

	bool Equal(std::optional<ThemeRgb> a, ThemeRgb b) {
		return a && a->r == b.r && a->g == b.g && a->b == b.b;
	}

} // namespace

TEST_CASE("a theme change the toolkit cannot follow waits for a restart", "[theme_recolor]") {
	CHECK(DecideThemeSwitch(true, true, false) == ThemeSwitchOutcome::Applied);
	CHECK(DecideThemeSwitch(false, true, false) == ThemeSwitchOutcome::RestartRequired);
	CHECK(DecideThemeSwitch(false, true, true) == ThemeSwitchOutcome::Unchanged);
	CHECK(DecideThemeSwitch(true, false, false) == ThemeSwitchOutcome::Unchanged);
}

TEST_CASE("a role's old colour becomes its new colour", "[theme_recolor]") {
	const std::array<ThemeColourPair, 2> pairs { {
		{ { 45, 45, 48 }, { 240, 240, 240 } }, // Surface
		{ { 230, 230, 230 }, { 0, 0, 0 } }, // Text
	} };
	const ThemeRecolorMap map = BuildThemeRecolorMap(pairs);
	CHECK(Equal(map.Map({ 45, 45, 48 }), { 240, 240, 240 }));
	CHECK(Equal(map.Map({ 230, 230, 230 }), { 0, 0, 0 }));
	CHECK_FALSE(map.Map({ 1, 2, 3 }).has_value()); // not a theme colour: left alone
	CHECK(map.Ambiguous().empty());
}

TEST_CASE("roles that share an old colour agree or are left alone", "[theme_recolor]") {
	const std::array<ThemeColourPair, 4> pairs { {
		{ { 30, 30, 30 }, { 255, 255, 255 } }, // Background
		{ { 30, 30, 30 }, { 255, 255, 255 } }, // another role, same both ways: fine
		{ { 60, 60, 60 }, { 200, 200, 200 } },
		{ { 60, 60, 60 }, { 220, 220, 220 } }, // same old colour, different new: ambiguous
	} };
	const ThemeRecolorMap map = BuildThemeRecolorMap(pairs);
	CHECK(Equal(map.Map({ 30, 30, 30 }), { 255, 255, 255 }));
	CHECK_FALSE(map.Map({ 60, 60, 60 }).has_value());
	REQUIRE(map.Ambiguous().size() == 1);
	CHECK(map.size() == 1);
}

TEST_CASE("a third role with an ambiguous colour stays ambiguous", "[theme_recolor]") {
	const std::array<ThemeColourPair, 3> pairs { {
		{ { 60, 60, 60 }, { 200, 200, 200 } },
		{ { 60, 60, 60 }, { 220, 220, 220 } },
		{ { 60, 60, 60 }, { 200, 200, 200 } },
	} };
	const ThemeRecolorMap map = BuildThemeRecolorMap(pairs);
	CHECK_FALSE(map.Map({ 60, 60, 60 }).has_value());
	CHECK(map.Ambiguous().size() == 1);
}
