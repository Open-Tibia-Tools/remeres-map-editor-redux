// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <sstream>

#include "ui/menubar/shortcut_map.h"

using namespace rme::ui::shortcuts;

TEST_CASE("shortcuts are compared in one canonical form", "[shortcuts]") {
	CHECK(CanonicalShortcut("Ctrl+Shift+K") == "CTRL+SHIFT+K");
	CHECK(CanonicalShortcut("shift+ctrl+k") == "CTRL+SHIFT+K");
	CHECK(CanonicalShortcut(" Alt + Ctrl + Del ") == "CTRL+ALT+DELETE");
	CHECK(CanonicalShortcut("Control+Delete") == "CTRL+DELETE");
	CHECK(CanonicalShortcut("F9") == "F9");
	CHECK(CanonicalShortcut("Ctrl++") == "CTRL++");
	CHECK(CanonicalShortcut("Ctrl+-") == "CTRL+-");
	CHECK(CanonicalShortcut("PgUp") == CanonicalShortcut("PageUp"));
	CHECK(CanonicalShortcut("").empty());
	CHECK(CanonicalShortcut("Ctrl+Shift").empty());
}

TEST_CASE("a changed shortcut wins over the default, and setting the default drops the change", "[shortcuts]") {
	ShortcutOverrides overrides;
	CHECK(EffectiveShortcut(overrides, "UNDO", "Ctrl+Z") == "Ctrl+Z");

	SetShortcut(overrides, "UNDO", "Ctrl+Alt+Z", "Ctrl+Z");
	CHECK(EffectiveShortcut(overrides, "UNDO", "Ctrl+Z") == "Ctrl+Alt+Z");

	SetShortcut(overrides, "UNDO", "", "Ctrl+Z");
	CHECK(overrides.contains("UNDO"));
	CHECK(EffectiveShortcut(overrides, "UNDO", "Ctrl+Z").empty());

	SetShortcut(overrides, "UNDO", "ctrl+z", "Ctrl+Z");
	CHECK_FALSE(overrides.contains("UNDO"));

	SetShortcut(overrides, "NEW_VIEW", "", "");
	CHECK_FALSE(overrides.contains("NEW_VIEW"));
}

TEST_CASE("commands sharing a key combination are reported together", "[shortcuts]") {
	const std::vector<CommandShortcut> commands {
		{ "UNDO", "Ctrl+Z" },
		{ "REDO", "Ctrl+Shift+Z" },
		{ "PASTE", "ctrl+z" },
		{ "ZOOM_IN", "" },
		{ "ZOOM_OUT", "" },
		{ "COPY", "Shift+Ctrl+Z" },
		{ "SAVE", "Ctrl+S" },
	};
	const auto conflicts = FindConflicts(commands);
	REQUIRE(conflicts.size() == 2);
	CHECK(conflicts[0] == std::vector<std::string> { "UNDO", "PASTE" });
	CHECK(conflicts[1] == std::vector<std::string> { "REDO", "COPY" });
}

TEST_CASE("changes are kept in the [shortcuts] section of config.toml", "[shortcuts]") {
	toml::table root = toml::parse(R"(
[general]
use_updater = true

[shortcuts]
UNDO = "Ctrl+Alt+Z"
SAVE = ""
BROKEN = 5
)");

	const ShortcutOverrides read = ReadOverrides(root);
	CHECK(read.size() == 2);
	CHECK(read.at("UNDO") == "Ctrl+Alt+Z");
	CHECK(read.at("SAVE").empty());

	ShortcutOverrides changed = read;
	changed["REDO"] = "Ctrl+Y";
	WriteOverrides(root, changed);
	CHECK(ReadOverrides(root) == changed);
	CHECK(root["general"]["use_updater"].value_or(false));

	std::ostringstream text;
	text << root;
	CHECK(ReadOverrides(toml::parse(text.str())) == changed);

	WriteOverrides(root, {});
	CHECK_FALSE(root.contains("shortcuts"));
	CHECK(root.contains("general"));
}
