// Enum class keys of the settings store, the menu actions and the hotkey slots: their index and
// offset helpers and the settings bounds checks. Linked into the test_magic_wand_plan full-editor
// binary (see CMakeLists.txt), since these headers pull in wx.
#include "app/main.h"
#include "app/settings.h"
#include "editor/hotkey_manager.h"
#include "ui/main_menubar.h"

#include <catch2/catch_test_macros.hpp>

#include <set>

TEST_CASE("Config::Index numbers the keys from zero, LAST is the key count", "[settings_keys]") {
	CHECK(Config::Index(Config::NONE) == 0);
	CHECK(Config::Index(Config::VERSION_ID) == 1);
	CHECK(Config::Index(Config::LAST) == Config::Index(Config::SHOW_MISSING_GROUND) + 1);
	CHECK(Config::Index(Config::HOTKEY_9) - Config::Index(Config::HOTKEY_0) == 9);
}

TEST_CASE("settings ignore keys outside the store", "[settings_keys]") {
	// LAST is one past the store: reading or writing it must not touch memory (the old check was > LAST).
	Settings settings;
	settings.setInteger(Config::LAST, 7);
	settings.setString(Config::LAST, "x");
	settings.setFloat(Config::LAST, 1.5f);
	settings.setUnsignedInteger(Config::LAST, 9u);
	CHECK(settings.getInteger(Config::LAST) == 0);
	CHECK_FALSE(settings.getBoolean(Config::LAST));
	CHECK(settings.getUnsignedInteger(Config::LAST) == 0u);
	CHECK(settings.getFloat(Config::LAST) == 0.0f);
	CHECK(settings.getString(Config::LAST).empty());

	// The last real key still works.
	settings.setInteger(Config::SHOW_MISSING_GROUND, 1);
	CHECK(settings.getInteger(Config::SHOW_MISSING_GROUND) == 1);
	CHECK(settings.getBoolean(Config::SHOW_MISSING_GROUND));
}

TEST_CASE("menu action offsets follow the enum and floors map to FLOOR_n", "[menubar_keys]") {
	CHECK(MenuBar::Offset(MenuBar::NEW) == 0);
	CHECK(MenuBar::Offset(MenuBar::OPEN) == 1);
	std::set<int> offsets;
	for (int floor = 0; floor <= 15; ++floor) {
		const MenuBar::ActionID action = MenuBar::FloorAction(floor);
		CHECK(MenuBar::Offset(action) == MenuBar::Offset(MenuBar::FLOOR_0) + floor);
		offsets.insert(MenuBar::Offset(action));
	}
	CHECK(offsets.size() == 16);
	CHECK(MenuBar::FloorAction(0) == MenuBar::FLOOR_0);
	CHECK(MenuBar::FloorAction(15) == MenuBar::FLOOR_15);
}

TEST_CASE("hotkey slots map to HOTKEY_0..HOTKEY_9 and nothing else", "[hotkey_keys]") {
	for (int slot = 0; slot < HotkeyManager::SLOT_COUNT; ++slot) {
		const auto key = HotkeyManager::SettingsKey(slot);
		REQUIRE(key.has_value());
		CHECK(Config::Index(*key) == Config::Index(Config::HOTKEY_0) + static_cast<size_t>(slot));
	}
	CHECK(HotkeyManager::SettingsKey(9) == Config::HOTKEY_9);
	CHECK_FALSE(HotkeyManager::SettingsKey(-1).has_value());
	CHECK_FALSE(HotkeyManager::SettingsKey(HotkeyManager::SLOT_COUNT).has_value());
}
