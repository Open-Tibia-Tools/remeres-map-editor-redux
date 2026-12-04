// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>
#include <toml++/toml.h>

#include <sstream>
#include <string>

#include "game/preview_preferences_codec.h"

namespace {

	Outfit MakeOutfit(int type, int head, int body, int legs, int feet, int addons, int mount) {
		Outfit outfit(type, head, body, legs, feet, addons);
		outfit.lookMount = mount;
		return outfit;
	}

	void RequireSameOutfit(const Outfit& a, const Outfit& b) {
		REQUIRE(a.lookType == b.lookType);
		REQUIRE(a.lookHead == b.lookHead);
		REQUIRE(a.lookBody == b.lookBody);
		REQUIRE(a.lookLegs == b.lookLegs);
		REQUIRE(a.lookFeet == b.lookFeet);
		REQUIRE(a.lookAddon == b.lookAddon);
		REQUIRE(a.lookMount == b.lookMount);
	}

	PreviewPreferencesState SampleState() {
		PreviewPreferencesState state;
		state.speed = 640;
		state.name = "Knight";
		state.outfit = MakeOutfit(131, 1, 2, 3, 4, 3, 368);
		state.favorites.push_back({ MakeOutfit(128, 78, 69, 58, 76, 1, 0), "Citizen", 220, "town" });
		state.favorites.push_back({ MakeOutfit(152, 0, 0, 0, 0, 0, 0), "Hunter", 900, "" });
		return state;
	}

} // namespace

TEST_CASE("Preview preferences survive a config.toml write and read", "[preview_preferences]") {
	const PreviewPreferencesState original = SampleState();

	toml::table root;
	toml::table section;
	rme::preview::WriteToToml(original, section);
	root.insert_or_assign(kPreviewPreferencesSection, std::move(section));

	std::ostringstream text;
	text << root;
	const toml::table parsed = toml::parse(text.str());
	const toml::table* parsedSection = parsed[kPreviewPreferencesSection].as_table();
	REQUIRE(parsedSection != nullptr);

	PreviewPreferencesState loaded;
	rme::preview::ReadFromToml(*parsedSection, loaded);

	REQUIRE(loaded.speed == original.speed);
	REQUIRE(loaded.name == original.name);
	RequireSameOutfit(loaded.outfit, original.outfit);
	REQUIRE(loaded.favorites.size() == original.favorites.size());
	for (size_t i = 0; i < original.favorites.size(); ++i) {
		REQUIRE(loaded.favorites[i].name == original.favorites[i].name);
		REQUIRE(loaded.favorites[i].label == original.favorites[i].label);
		REQUIRE(loaded.favorites[i].speed == original.favorites[i].speed);
		RequireSameOutfit(loaded.favorites[i].outfit, original.favorites[i].outfit);
	}
}

TEST_CASE("Missing or mistyped preview keys keep the current values", "[preview_preferences]") {
	const toml::table section = toml::parse(R"(
speed = "fast"
favorites = [ 1, { name = "Only", outfit = { type = 75 } } ]
)");

	PreviewPreferencesState state = SampleState();
	rme::preview::ReadFromToml(section, state);

	REQUIRE(state.speed == 640);
	REQUIRE(state.name == "Knight");
	REQUIRE(state.outfit.lookType == 131);
	REQUIRE(state.favorites.size() == 1);
	REQUIRE(state.favorites[0].name == "Only");
	REQUIRE(state.favorites[0].speed == kDefaultPreviewSpeed);
	REQUIRE(state.favorites[0].outfit.lookType == 75);
}

TEST_CASE("preferences.json from earlier versions is imported", "[preview_preferences]") {
	const nlohmann::json json = nlohmann::json::parse(R"({
		"speed": 300,
		"name": "Legacy",
		"last_outfit": { "type": 130, "head": 5, "body": 6, "legs": 7, "feet": 8, "addons": 2, "mount": 370 },
		"favorites": [
			{ "label": "pk", "name": "Red", "speed": 450, "outfit": { "type": 129, "head": 94 } },
			{ "name": "No outfit" }
		]
	})");

	PreviewPreferencesState state;
	rme::preview::ReadFromLegacyJson(json, state);

	REQUIRE(state.speed == 300);
	REQUIRE(state.name == "Legacy");
	RequireSameOutfit(state.outfit, MakeOutfit(130, 5, 6, 7, 8, 2, 370));
	REQUIRE(state.favorites.size() == 2);
	REQUIRE(state.favorites[0].label == "pk");
	REQUIRE(state.favorites[0].speed == 450);
	REQUIRE(state.favorites[0].outfit.lookType == 129);
	REQUIRE(state.favorites[0].outfit.lookHead == 94);
	REQUIRE(state.favorites[1].name == "No outfit");
	REQUIRE(state.favorites[1].speed == kDefaultPreviewSpeed);
	REQUIRE(state.favorites[1].outfit.lookType == 0);
}

TEST_CASE("A preferences.json with a wrong type is rejected", "[preview_preferences]") {
	const nlohmann::json json = nlohmann::json::parse(R"({ "speed": "fast" })");
	PreviewPreferencesState state;
	REQUIRE_THROWS(rme::preview::ReadFromLegacyJson(json, state));
}
