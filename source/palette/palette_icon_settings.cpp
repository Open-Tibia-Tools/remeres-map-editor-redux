#include "palette/palette_icon_settings.h"

#include "app/preferences/preferences_model.h"

#include <format>

using rme::app::preferences::IsListPaletteStyle;
using rme::app::preferences::IsSupportedPaletteTileSize;
using rme::app::preferences::TileSizeForPaletteStyle;

PaletteIconSettings ResolvePaletteIconSettings(int saved_tile_size, std::string_view saved_style) noexcept {
	return PaletteIconSettings {
		.tile_size = IsSupportedPaletteTileSize(saved_tile_size) ? saved_tile_size : TileSizeForPaletteStyle(saved_style, saved_tile_size),
		.list_mode = IsListPaletteStyle(saved_style),
	};
}

PaletteIconSettings WithPaletteTileSize(int tile_size) noexcept {
	return PaletteIconSettings {
		.tile_size = ResolveSupportedTileSize(tile_size),
		.list_mode = false,
	};
}

PaletteIconSettings WithPaletteListMode(PaletteIconSettings current, bool list_mode) noexcept {
	current.list_mode = list_mode;
	return current;
}

std::string PaletteStyleForIconSettings(const PaletteIconSettings& settings) {
	if (settings.list_mode) {
		return "List style";
	}
	return std::format("{0}x{0} px", settings.tile_size);
}

int ResolveSupportedTileSize(int tile_size) noexcept {
	return IsSupportedPaletteTileSize(tile_size) ? tile_size : 32;
}
