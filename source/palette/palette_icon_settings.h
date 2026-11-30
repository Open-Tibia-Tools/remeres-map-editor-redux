#ifndef RME_PALETTE_PALETTE_ICON_SETTINGS_H_
#define RME_PALETTE_PALETTE_ICON_SETTINGS_H_

#include <string>
#include <string_view>

// The icon size and list mode every palette page shares (Config::PALETTE_TILE_SIZE and
// Config::PALETTE_DYNAMIC_STYLE). Pure decisions only; reading and writing the settings
// happens in LoadPaletteIconSettings / StorePaletteIconSettings (palette_common.h).
struct PaletteIconSettings {
	int tile_size = 32;
	bool list_mode = false;

	bool operator==(const PaletteIconSettings&) const = default;
};

// The saved values as the palettes show them: an unsupported tile size falls back to the size
// the saved style names ("64x64 px", "128x128 px"), then to 32; every list spelling is list mode.
[[nodiscard]] PaletteIconSettings ResolvePaletteIconSettings(int saved_tile_size, std::string_view saved_style) noexcept;

// A tile size picked in a toolbar: grid mode at that size (an unsupported size becomes 32).
[[nodiscard]] PaletteIconSettings WithPaletteTileSize(int tile_size) noexcept;

// List mode switched on or off; the tile size stays the shared one in `current`.
[[nodiscard]] PaletteIconSettings WithPaletteListMode(PaletteIconSettings current, bool list_mode) noexcept;

// The Config::PALETTE_DYNAMIC_STYLE value: "List style" or "<n>x<n> px".
[[nodiscard]] std::string PaletteStyleForIconSettings(const PaletteIconSettings& settings);

// A saved icon size (also Config::BRUSH_ITEMS_ICON_SIZE): 32, 64 or 128; anything else becomes 32.
[[nodiscard]] int ResolveSupportedTileSize(int tile_size) noexcept;

#endif
