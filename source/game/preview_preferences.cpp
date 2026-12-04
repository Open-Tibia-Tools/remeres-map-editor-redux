#include "game/preview_preferences.h"

#include "app/settings.h"
#include "util/file_system.h"

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <wx/stdpaths.h>

#include <filesystem>
#include <fstream>
#include <utility>

PreviewPreferences g_preview_preferences;

void PreviewPreferences::load() {
	if (const toml::table* section = g_settings.getTable()[kPreviewPreferencesSection].as_table()) {
		rme::preview::ReadFromToml(*section, state);
		return;
	}

	if (importLegacyJson()) {
		save();
	}
}

void PreviewPreferences::save() {
	toml::table section;
	rme::preview::WriteToToml(state, section);
	g_settings.getTable().insert_or_assign(kPreviewPreferencesSection, std::move(section));
	g_settings.save();
}

bool PreviewPreferences::importLegacyJson() {
	const std::filesystem::path path = FileSystem::ToStdPath(wxStandardPaths::Get().GetUserDataDir()) / "preferences.json";
	std::ifstream file(path);
	if (!file.is_open()) {
		return false;
	}

	try {
		nlohmann::json json;
		file >> json;
		PreviewPreferencesState imported = state;
		rme::preview::ReadFromLegacyJson(json, imported);
		state = std::move(imported);
	} catch (const std::exception& e) {
		spdlog::error("Failed to import preview preferences from {}: {}", FileSystem::PathToUtf8(path), e.what());
		return false;
	}

	spdlog::info("Imported preview preferences from {} into config.toml", FileSystem::PathToUtf8(path));
	return true;
}
