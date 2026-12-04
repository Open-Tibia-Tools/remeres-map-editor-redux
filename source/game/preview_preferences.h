#ifndef RME_GAME_PREVIEW_PREFERENCES_H_
#define RME_GAME_PREVIEW_PREFERENCES_H_

#include "game/preview_preferences_codec.h"
#include <string>
#include <vector>

/**
 * The in-game preview character. Stored in the [preview] table of config.toml;
 * a preferences.json left in the user data directory by earlier versions is
 * imported once, when config.toml has no [preview] table yet.
 */
class PreviewPreferences {
public:
	void load();
	void save();

	const Outfit& getOutfit() const {
		return state.outfit;
	}
	void setOutfit(const Outfit& outfit) {
		state.outfit = outfit;
	}

	int getSpeed() const {
		return state.speed;
	}
	void setSpeed(int speed) {
		state.speed = speed;
	}

	const std::string& getName() const {
		return state.name;
	}
	void setName(const std::string& name) {
		state.name = name;
	}

	const std::vector<FavoriteItem>& getFavorites() const {
		return state.favorites;
	}
	void setFavorites(const std::vector<FavoriteItem>& favs) {
		state.favorites = favs;
	}
	void addFavorite(const FavoriteItem& item) {
		state.favorites.push_back(item);
	}

private:
	bool importLegacyJson();

	PreviewPreferencesState state;
};

extern PreviewPreferences g_preview_preferences;

#endif
