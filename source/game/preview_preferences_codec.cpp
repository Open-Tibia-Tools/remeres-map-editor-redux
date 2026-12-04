#include "game/preview_preferences_codec.h"

#include <nlohmann/json.hpp>

#include <utility>

namespace {

	toml::table OutfitToToml(const Outfit& outfit) {
		return toml::table {
			{ "type", outfit.lookType },
			{ "head", outfit.lookHead },
			{ "body", outfit.lookBody },
			{ "legs", outfit.lookLegs },
			{ "feet", outfit.lookFeet },
			{ "addons", outfit.lookAddon },
			{ "mount", outfit.lookMount },
		};
	}

	Outfit OutfitFromToml(const toml::table& table) {
		Outfit outfit;
		outfit.lookType = table["type"].value_or(0);
		outfit.lookHead = table["head"].value_or(0);
		outfit.lookBody = table["body"].value_or(0);
		outfit.lookLegs = table["legs"].value_or(0);
		outfit.lookFeet = table["feet"].value_or(0);
		outfit.lookAddon = table["addons"].value_or(0);
		outfit.lookMount = table["mount"].value_or(0);
		return outfit;
	}

	Outfit OutfitFromJson(const nlohmann::json& json) {
		Outfit outfit;
		outfit.lookType = json.value("type", 0);
		outfit.lookHead = json.value("head", 0);
		outfit.lookBody = json.value("body", 0);
		outfit.lookLegs = json.value("legs", 0);
		outfit.lookFeet = json.value("feet", 0);
		outfit.lookAddon = json.value("addons", 0);
		outfit.lookMount = json.value("mount", 0);
		return outfit;
	}

	FavoriteItem FavoriteFromJson(const nlohmann::json& json) {
		FavoriteItem favorite;
		favorite.label = json.value("label", "");
		favorite.name = json.value("name", "");
		favorite.speed = json.value("speed", kDefaultPreviewSpeed);
		if (json.contains("outfit")) {
			favorite.outfit = OutfitFromJson(json.at("outfit"));
		}
		return favorite;
	}

} // namespace

namespace rme::preview {

	void WriteToToml(const PreviewPreferencesState& state, toml::table& section) {
		section.insert_or_assign("speed", state.speed);
		section.insert_or_assign("name", state.name);
		section.insert_or_assign("last_outfit", OutfitToToml(state.outfit));

		toml::array favorites;
		for (const FavoriteItem& favorite : state.favorites) {
			toml::table entry {
				{ "label", favorite.label },
				{ "name", favorite.name },
				{ "speed", favorite.speed },
			};
			entry.insert_or_assign("outfit", OutfitToToml(favorite.outfit));
			favorites.push_back(std::move(entry));
		}
		section.insert_or_assign("favorites", std::move(favorites));
	}

	void ReadFromToml(const toml::table& section, PreviewPreferencesState& state) {
		state.speed = section["speed"].value_or(state.speed);
		state.name = section["name"].value_or(state.name);
		if (const toml::table* outfit = section["last_outfit"].as_table()) {
			state.outfit = OutfitFromToml(*outfit);
		}
		if (const toml::array* favorites = section["favorites"].as_array()) {
			state.favorites.clear();
			for (const toml::node& node : *favorites) {
				const toml::table* entry = node.as_table();
				if (!entry) {
					continue;
				}
				FavoriteItem favorite;
				favorite.label = (*entry)["label"].value_or(std::string {});
				favorite.name = (*entry)["name"].value_or(std::string {});
				favorite.speed = (*entry)["speed"].value_or(kDefaultPreviewSpeed);
				if (const toml::table* outfit = (*entry)["outfit"].as_table()) {
					favorite.outfit = OutfitFromToml(*outfit);
				}
				state.favorites.push_back(std::move(favorite));
			}
		}
	}

	void ReadFromLegacyJson(const nlohmann::json& json, PreviewPreferencesState& state) {
		if (json.contains("speed")) {
			state.speed = json.at("speed").get<int>();
		}
		if (json.contains("name")) {
			state.name = json.at("name").get<std::string>();
		}
		if (json.contains("last_outfit")) {
			state.outfit = OutfitFromJson(json.at("last_outfit"));
		}
		if (json.contains("favorites")) {
			state.favorites.clear();
			for (const nlohmann::json& entry : json.at("favorites")) {
				state.favorites.push_back(FavoriteFromJson(entry));
			}
		}
	}

} // namespace rme::preview
