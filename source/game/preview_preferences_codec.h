#ifndef RME_GAME_PREVIEW_PREFERENCES_CODEC_H_
#define RME_GAME_PREVIEW_PREFERENCES_CODEC_H_

#include "game/outfit.h"

#include <nlohmann/json_fwd.hpp>
#include <toml++/toml.h>

#include <string>
#include <string_view>
#include <vector>

inline constexpr int kDefaultPreviewSpeed = 220;

/** Table in config.toml that holds the in-game preview character. */
inline constexpr std::string_view kPreviewPreferencesSection = "preview";

struct FavoriteItem {
	Outfit outfit;
	std::string name;
	int speed = kDefaultPreviewSpeed;
	std::string label;
};

/** The preview character: its outfit, name and speed, and the saved favorites. */
struct PreviewPreferencesState {
	Outfit outfit;
	int speed = kDefaultPreviewSpeed;
	std::string name = "You";
	std::vector<FavoriteItem> favorites;
};

namespace rme::preview {

	/** Writes the state into the [preview] table, replacing the keys it owns. */
	void WriteToToml(const PreviewPreferencesState& state, toml::table& section);

	/** Reads the [preview] table. Missing or mistyped keys keep the value already in state. */
	void ReadFromToml(const toml::table& section, PreviewPreferencesState& state);

	/**
	 * Reads the preferences.json earlier versions kept in the user data directory.
	 * Throws nlohmann::json::exception when a value has the wrong type.
	 */
	void ReadFromLegacyJson(const nlohmann::json& json, PreviewPreferencesState& state);

} // namespace rme::preview

#endif
