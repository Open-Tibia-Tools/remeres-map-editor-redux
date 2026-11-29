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

TEST_CASE("roles that share an old colour follow the first role", "[theme_recolor]") {
	const std::array<ThemeColourPair, 4> pairs { {
		{ { 30, 30, 30 }, { 255, 255, 255 } }, // Background
		{ { 30, 30, 30 }, { 255, 255, 255 } }, // another role, same both ways: fine
		{ { 60, 60, 60 }, { 200, 200, 200 } },
		{ { 60, 60, 60 }, { 220, 220, 220 } }, // same old colour, different new: ambiguous
	} };
	const ThemeRecolorMap map = BuildThemeRecolorMap(pairs);
	CHECK(Equal(map.Map({ 30, 30, 30 }), { 255, 255, 255 }));
	// Shared by roles whose new colours differ: the first listed role decides, so the colour
	// still changes instead of staying in the old theme.
	CHECK(Equal(map.Map({ 60, 60, 60 }), { 200, 200, 200 }));
	REQUIRE(map.Ambiguous().size() == 1);
	CHECK(map.size() == 2);
}

TEST_CASE("a third role with a shared colour keeps the first role's mapping", "[theme_recolor]") {
	const std::array<ThemeColourPair, 3> pairs { {
		{ { 60, 60, 60 }, { 200, 200, 200 } },
		{ { 60, 60, 60 }, { 220, 220, 220 } },
		{ { 60, 60, 60 }, { 200, 200, 200 } },
	} };
	const ThemeRecolorMap map = BuildThemeRecolorMap(pairs);
	CHECK(Equal(map.Map({ 60, 60, 60 }), { 200, 200, 200 }));
	CHECK(map.Ambiguous().size() == 1);
}

TEST_CASE("the light theme's shared white follows whichever role is listed first", "[theme_recolor]") {
	// Light Background, CardBase and TextOnAccent are all white; in dark they differ.
	const std::array<ThemeColourPair, 3> fills_first { {
		{ { 255, 255, 255 }, { 30, 30, 30 } }, // Background
		{ { 255, 255, 255 }, { 50, 50, 55 } }, // CardBase
		{ { 255, 255, 255 }, { 255, 255, 255 } }, // TextOnAccent
	} };
	CHECK(Equal(BuildThemeRecolorMap(fills_first).Map({ 255, 255, 255 }), { 30, 30, 30 }));
	const std::array<ThemeColourPair, 2> text_first { {
		{ { 255, 255, 255 }, { 255, 255, 255 } }, // TextOnAccent
		{ { 255, 255, 255 }, { 30, 30, 30 } }, // Background
	} };
	CHECK(Equal(BuildThemeRecolorMap(text_first).Map({ 255, 255, 255 }), { 255, 255, 255 }));
}
