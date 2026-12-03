#include "ui/theme_font.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("DecideStandardFontAction keeps fonts when standard face is unavailable", "[theme_font]") {
	REQUIRE(DecideStandardFontAction(false, false, "", "") == StandardFontAction::KeepExisting);
	REQUIRE(DecideStandardFontAction(true, false, "Segoe UI", "") == StandardFontAction::KeepExisting);
}

TEST_CASE("DecideStandardFontAction assigns default theme font when current font is invalid", "[theme_font]") {
	REQUIRE(DecideStandardFontAction(false, false, "", "Verdana") == StandardFontAction::UseDefaultThemeFont);
	REQUIRE(DecideStandardFontAction(false, true, "", "Verdana") == StandardFontAction::UseDefaultThemeFont);
}

TEST_CASE("DecideStandardFontAction preserves monospace teletype and matching Verdana fonts case-insensitively", "[theme_font]") {
	REQUIRE(DecideStandardFontAction(true, true, "Consolas", "Verdana") == StandardFontAction::KeepExisting);
	REQUIRE(DecideStandardFontAction(true, false, "Verdana", "Verdana") == StandardFontAction::KeepExisting);
	REQUIRE(DecideStandardFontAction(true, false, "verdana", "Verdana") == StandardFontAction::KeepExisting);
}

TEST_CASE("DecideStandardFontAction replaces non-Verdana GUI font faces while preserving style", "[theme_font]") {
	REQUIRE(DecideStandardFontAction(true, false, "Segoe UI", "Verdana") == StandardFontAction::ReplaceFacePreservingStyle);
	REQUIRE(DecideStandardFontAction(true, false, "Arial", "Verdana") == StandardFontAction::ReplaceFacePreservingStyle);
	REQUIRE(DecideStandardFontAction(true, false, "", "Verdana") == StandardFontAction::ReplaceFacePreservingStyle);
}
