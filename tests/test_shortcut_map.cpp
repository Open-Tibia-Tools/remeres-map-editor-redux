// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <sstream>
#include <string>
#include <vector>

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
	CHECK(CanonicalShortcut("Page Up") == "PAGEUP");
	CHECK(CanonicalShortcut("Ctrl+Num +") == "CTRL+KP_ADD");
	CHECK(CanonicalShortcut("Shift+Num -") == "SHIFT+KP_SUBTRACT");
	CHECK(CanonicalShortcut("KP_Add") == CanonicalShortcut("Num +"));
	CHECK(CanonicalShortcut("Num Lock") == "NUM_LOCK");
	CHECK(CanonicalShortcut("Ctrl-X") == "CTRL+X");
	CHECK(CanonicalShortcut("RawCtrl+X") == "CTRL+X");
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
)");

	const ShortcutOverrides read = ReadOverrides(root).overrides;
	CHECK(read.size() == 2);
	CHECK(read.at("UNDO") == "Ctrl+Alt+Z");
	CHECK(read.at("SAVE").empty());

	ShortcutOverrides changed = read;
	changed["REDO"] = "Ctrl+Y";
	changed.erase("SAVE");
	ApplyChanges(root, DiffOverrides(read, changed));
	CHECK(ReadOverrides(root).overrides == changed);
	CHECK(root["general"]["use_updater"].value_or(false));

	std::ostringstream text;
	text << root;
	CHECK(ReadOverrides(toml::parse(text.str())).overrides == changed);

	ApplyChanges(root, DiffOverrides(changed, {}));
	CHECK_FALSE(root.contains("shortcuts"));
	CHECK(root.contains("general"));
}

TEST_CASE("only the shortcuts that differ are changes", "[shortcuts]") {
	const ShortcutOverrides before { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "" }, { "COPY", "Ctrl+K" } };
	const ShortcutOverrides after { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "F2" }, { "REDO", "Ctrl+Y" } };
	const ShortcutChanges changes = DiffOverrides(before, after);
	CHECK(changes.size() == 3);
	CHECK(changes.at("SAVE") == "F2");
	CHECK(changes.at("REDO") == "Ctrl+Y");
	CHECK_FALSE(changes.at("COPY").has_value());
	CHECK(DiffOverrides(before, before).empty());
}

TEST_CASE("saving shortcuts keeps the [shortcuts] entries it does not understand", "[shortcuts]") {
	toml::table root = toml::parse(R"(
[shortcuts]
UNDO = "Ctrl+Alt+Z"
BROKEN = 5
NESTED = { key = "x" }
TYPO = "Ctrl+Nope"
)");
	ApplyChanges(root, ShortcutChanges { { "UNDO", std::nullopt }, { "REDO", "Ctrl+Y" } });

	const toml::table* section = root["shortcuts"].as_table();
	REQUIRE(section != nullptr);
	CHECK_FALSE(section->contains("UNDO"));
	CHECK((*section)["REDO"].value_or(std::string()) == "Ctrl+Y");
	CHECK((*section)["BROKEN"].value_or(0) == 5);
	CHECK((*section)["NESTED"].is_table());
	CHECK((*section)["TYPO"].value_or(std::string()) == "Ctrl+Nope");

	// Removing the last understood entry keeps the section for the others.
	ApplyChanges(root, ShortcutChanges { { "REDO", std::nullopt } });
	CHECK(root["shortcuts"]["BROKEN"].value_or(0) == 5);
}

TEST_CASE("a [shortcuts] value that is not a table is only replaced to store a shortcut", "[shortcuts]") {
	toml::table root = toml::parse("shortcuts = 7\n");
	ApplyChanges(root, ShortcutChanges { { "UNDO", std::nullopt } });
	CHECK(root["shortcuts"].value_or(0) == 7);

	ApplyChanges(root, ShortcutChanges { { "UNDO", "Ctrl+Alt+Z" } });
	CHECK(root["shortcuts"]["UNDO"].value_or(std::string()) == "Ctrl+Alt+Z");
}

TEST_CASE("ignored [shortcuts] entries are reported", "[shortcuts]") {
	const ReadResult entries = ReadOverrides(toml::parse(R"(
[shortcuts]
UNDO = "Ctrl+Alt+Z"
BROKEN = 5
)"));
	CHECK(entries.overrides.size() == 1);
	REQUIRE(entries.warnings.size() == 1);
	CHECK(entries.warnings[0].find("BROKEN") != std::string::npos);

	const ReadResult not_table = ReadOverrides(toml::parse("shortcuts = 7\n"));
	CHECK(not_table.overrides.empty());
	REQUIRE(not_table.warnings.size() == 1);
	CHECK(not_table.warnings[0].find("[shortcuts]") != std::string::npos);

	CHECK(ReadOverrides(toml::parse("[general]\n")).warnings.empty());
}

TEST_CASE("shortcuts wxWidgets cannot read are dropped with a warning", "[shortcuts]") {
	ShortcutOverrides overrides { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "" }, { "COPY", "Ctrl+Nope" } };
	const auto warnings = DropInvalidShortcuts(overrides, [](const std::string& shortcut) { return shortcut != "Ctrl+Nope"; });
	CHECK(overrides == ShortcutOverrides { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "" } });
	REQUIRE(warnings.size() == 1);
	CHECK(warnings[0].find("COPY") != std::string::npos);
}

TEST_CASE("saving keeps shortcut changes another editor instance saved meanwhile", "[shortcuts]") {
	// Both instances loaded UNDO = Ctrl+Alt+Z.
	const ShortcutOverrides loaded { { "UNDO", "Ctrl+Alt+Z" } };
	toml::table memory = toml::parse("[general]\nuse_updater = true\n[shortcuts]\nUNDO = \"Ctrl+Alt+Z\"\n");
	// The other instance then saved REDO and dropped UNDO.
	const toml::table disk = toml::parse("[shortcuts]\nREDO = \"Ctrl+Y\"\n");

	// This instance changes only COPY.
	ShortcutOverrides edited = loaded;
	edited["COPY"] = "Ctrl+K";
	CopySavedSection(memory, disk);
	ApplyChanges(memory, DiffOverrides(loaded, edited));

	const ShortcutOverrides expected { { "REDO", "Ctrl+Y" }, { "COPY", "Ctrl+K" } };
	CHECK(ReadOverrides(memory).overrides == expected);
	CHECK(memory["general"]["use_updater"].value_or(false));

	// A config.toml without [shortcuts] on disk drops the stale section.
	CopySavedSection(memory, toml::table {});
	CHECK_FALSE(memory.contains("shortcuts"));
}

TEST_CASE("keys the map canvas handles are recognized", "[shortcuts]") {
	CHECK(MapKeyUse("Left").has_value());
	CHECK(MapKeyUse("Ctrl+Up").has_value());
	CHECK(MapKeyUse("Num Up").has_value());
	CHECK(MapKeyUse("Page Up").has_value());
	CHECK(MapKeyUse("Num +").has_value());
	CHECK(MapKeyUse("Tab").has_value());
	CHECK(MapKeyUse("5") == "uses a brush or position hotkey");
	CHECK(MapKeyUse("Ctrl+5") == "stores a brush or position hotkey");
	CHECK(MapKeyUse("Space") == "switches between drawing and selection");
	CHECK(MapKeyUse("Ctrl+Space") == "refreshes the doodad preview");
	CHECK(MapKeyUse("Shift+Z").has_value());
	CHECK(MapKeyUse("Delete").has_value());
	CHECK(MapKeyUse("Q").has_value());
	CHECK(MapKeyUse("[").has_value());

	// The canvas passes these on.
	CHECK_FALSE(MapKeyUse("Ctrl+Tab").has_value());
	CHECK_FALSE(MapKeyUse("Ctrl+Z").has_value());
	CHECK_FALSE(MapKeyUse("Alt+X").has_value());
	CHECK_FALSE(MapKeyUse("F5").has_value());
	CHECK_FALSE(MapKeyUse("Ctrl+Shift+K").has_value());
	CHECK_FALSE(MapKeyUse("Num 5").has_value());
	CHECK_FALSE(MapKeyUse("").has_value());
}

TEST_CASE("changed shortcuts on map keys are listed", "[shortcuts]") {
	const ShortcutChanges changes { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "Tab" }, { "COPY", "" }, { "PASTE", "Ctrl+3" }, { "CUT", std::nullopt } };
	const auto clashes = FindMapKeyClashes(changes);
	REQUIRE(clashes.size() == 2);
	CHECK(clashes[0].action == "PASTE");
	CHECK(clashes[0].map_use == "stores a brush or position hotkey");
	CHECK(clashes[1].action == "SAVE");
	CHECK(clashes[1].shortcut == "Tab");
}

TEST_CASE("the shortcut filter follows changed shortcuts and keeps the edited command", "[shortcuts]") {
	std::vector<ListedCommand> commands {
		{ "UNDO", "Edit > Undo", "Ctrl+Z" },
		{ "REDO", "Edit > Redo", "Ctrl+Shift+Z" },
		{ "SAVE", "File > Save", "Ctrl+S" },
	};
	CHECK(VisibleCommands(commands, "ctrl+z", std::nullopt) == std::vector<size_t> { 0 });
	CHECK(VisibleCommands(commands, "EDIT", std::nullopt) == std::vector<size_t> { 0, 1 });
	CHECK(VisibleCommands(commands, "", std::nullopt).size() == 3);

	// SAVE now uses Ctrl+Z too: it joins the filtered rows.
	commands[2].shortcut = "Ctrl+Z";
	CHECK(VisibleCommands(commands, "ctrl+z", "SAVE") == std::vector<size_t> { 0, 2 });

	// UNDO, being edited, no longer matches but stays listed; it leaves on the next filter change.
	commands[0].shortcut = "Ctrl+K";
	CHECK(VisibleCommands(commands, "ctrl+z", "UNDO") == std::vector<size_t> { 0, 2 });
	CHECK(VisibleCommands(commands, "ctrl+z", std::nullopt) == std::vector<size_t> { 2 });
}

TEST_CASE("any settings save keeps the shortcuts on disk instead of a stale copy", "[shortcuts]") {
	// This instance loaded no shortcuts; another one saved UNDO since.
	toml::table memory = toml::parse("[general]\nuse_updater = false\n");
	const toml::table disk = toml::parse("[general]\nuse_updater = true\n[shortcuts]\nUNDO = \"Ctrl+Alt+Z\"\nBROKEN = 5\n");

	CopySavedSection(memory, disk);
	CHECK(ReadOverrides(memory).overrides == ShortcutOverrides { { "UNDO", "Ctrl+Alt+Z" } });
	CHECK(memory["shortcuts"]["BROKEN"].value_or(0) == 5);
	// Other sections stay this instance's own.
	CHECK_FALSE(memory["general"]["use_updater"].value_or(true));
}

TEST_CASE("Reset All resets only the commands of this menu", "[shortcuts]") {
	ShortcutOverrides overrides { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "" }, { "OTHER_BUILD_ACTION", "F12" } };
	const std::array<std::string, 3> menu_actions { "UNDO", "SAVE", "REDO" };
	ResetToDefaults(overrides, menu_actions);
	CHECK(overrides == ShortcutOverrides { { "OTHER_BUILD_ACTION", "F12" } });

	// Saving that removes only the reset commands from config.toml.
	toml::table root = toml::parse("[shortcuts]\nUNDO = \"Ctrl+Alt+Z\"\nSAVE = \"\"\nOTHER_BUILD_ACTION = \"F12\"\n");
	ApplyChanges(root, DiffOverrides(ShortcutOverrides { { "UNDO", "Ctrl+Alt+Z" }, { "SAVE", "" }, { "OTHER_BUILD_ACTION", "F12" } }, overrides));
	CHECK(ReadOverrides(root).overrides == overrides);
}

TEST_CASE("a key press in the shortcut field is captured, passed on or ignored", "[shortcuts]") {
	// Esc alone leaves the field; with a modifier it is a shortcut like any other.
	CHECK(DecideCaptureKey(CapturedKey { .is_escape = true }) == CaptureKeyAction::LeaveField);
	CHECK(DecideCaptureKey(CapturedKey { .is_escape = true, .shift = true }) == CaptureKeyAction::Capture);
	// Tab and Shift+Tab move the focus; Ctrl+Tab and Alt+Tab are captured.
	CHECK(DecideCaptureKey(CapturedKey { .is_tab = true }) == CaptureKeyAction::PassOn);
	CHECK(DecideCaptureKey(CapturedKey { .is_tab = true, .shift = true }) == CaptureKeyAction::PassOn);
	CHECK(DecideCaptureKey(CapturedKey { .is_tab = true, .ctrl = true }) == CaptureKeyAction::Capture);
	CHECK(DecideCaptureKey(CapturedKey { .is_tab = true, .alt = true }) == CaptureKeyAction::Capture);
	// A modifier alone and a key without an accelerator name do nothing.
	CHECK(DecideCaptureKey(CapturedKey { .is_modifier = true, .ctrl = true }) == CaptureKeyAction::Ignore);
	CHECK(DecideCaptureKey(CapturedKey { .has_name = false }) == CaptureKeyAction::Ignore);
	CHECK(DecideCaptureKey(CapturedKey { .ctrl = true, .shift = true }) == CaptureKeyAction::Capture);
}

TEST_CASE("key codes between ASCII and the first special key have no accelerator name", "[shortcuts]") {
	constexpr int kFirstSpecial = 300; // WXK_START
	CHECK_FALSE(IsUnnamedKeyCode('K', kFirstSpecial));
	CHECK_FALSE(IsUnnamedKeyCode(127, kFirstSpecial));
	CHECK(IsUnnamedKeyCode(128, kFirstSpecial));
	CHECK(IsUnnamedKeyCode(0xDF, kFirstSpecial)); // ß
	CHECK(IsUnnamedKeyCode(299, kFirstSpecial));
	CHECK_FALSE(IsUnnamedKeyCode(kFirstSpecial, kFirstSpecial));
	CHECK_FALSE(IsUnnamedKeyCode(340, kFirstSpecial)); // F1
}
