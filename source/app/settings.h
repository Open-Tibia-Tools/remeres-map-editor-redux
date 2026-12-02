//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#ifndef RME_SETTINGS_H_
#define RME_SETTINGS_H_

#include "app/main.h"

#include <toml++/toml.h>
#include <variant>
#include <functional>
#include <vector>

namespace Config {
    // Scoped (#1161): no implicit conversion to an integer. `using enum` keeps the short `Config::NAME` spelling.
    enum class Key : uint32_t {
        NONE,
        VERSION_ID,

        USE_CUSTOM_DATA_DIRECTORY,
        DATA_DIRECTORY,
        EXTENSIONS_DIRECTORY,

        MERGE_MOVE,
        TEXTURE_MANAGEMENT,
        TEXTURE_CLEAN_PULSE,
        TEXTURE_CLEAN_THRESHOLD,
        TEXTURE_LONGEVITY,
        HARD_REFRESH_RATE,
        SOFTWARE_CLEAN_THRESHOLD,
        SOFTWARE_CLEAN_SIZE,
        TRANSPARENT_FLOORS,
        TRANSPARENT_FLOORS_SHADE,
        TRANSPARENT_ITEMS,
        SHOW_INGAME_BOX,
        SHOW_GRID,
        SHOW_EXTRA,
        SHOW_ALL_FLOORS,
        SHOW_CREATURES,
        SHOW_SPAWNS,
        SHOW_HOUSES,
        SHOW_SHADE,
        SHOW_SPECIAL_TILES,
        HIGHLIGHT_ITEMS,
        SHOW_ITEMS,
        SHOW_BLOCKING,
        SHOW_TOOLTIPS,
        SHOW_PREVIEW,
        SHOW_WALL_HOOKS,
        SHOW_AS_MINIMAP,
        SHOW_ONLY_TILEFLAGS,
        SHOW_ONLY_MODIFIED_TILES,
        SHOW_AUTOBORDER_PREVIEW,
        DRAW_ON_FLOOR_BELOW,
        DRAW_ON_FLOOR_BELOW_OFFSET_X,
        DRAW_ON_FLOOR_BELOW_OFFSET_Y,
        HIDE_ITEMS_WHEN_ZOOMED,
        GROUP_ACTIONS,
        SCROLL_SPEED,
        ZOOM_SPEED,
        UNDO_SIZE,
        UNDO_MEM_SIZE,
        MERGE_PASTE,
        SELECTION_TYPE,
        COMPENSATED_SELECT,
        PIXEL_PERFECT_SELECTION,
        MAGIC_WAND_MODE,
        BORDER_IS_GROUND,
        BORDERIZE_PASTE,
        BORDERIZE_DRAG,
        BORDERIZE_DRAG_THRESHOLD,
        ICON_BACKGROUND,
        ALWAYS_MAKE_BACKUP,
        USE_AUTOMAGIC,
        HOUSE_BRUSH_REMOVE_ITEMS,
        AUTO_ASSIGN_DOORID,
        ERASER_LEAVE_UNIQUE,
        DOODAD_BRUSH_ERASE_LIKE,
        WARN_FOR_DUPLICATE_ID,
        USE_UPDATER,
        SAVE_WITH_OTB_MAGIC_NUMBER,
        WAYPOINT_STORAGE_FORMAT,

        USE_LARGE_CONTAINER_ICONS,
        PALETTE_COL_COUNT,

        ASSETS_DATA_DIRS,
        DEFAULT_CLIENT_VERSION,
        CHECK_SIGNATURES,

        CURSOR_RED,
        CURSOR_GREEN,
        CURSOR_BLUE,
        CURSOR_ALPHA,

        CURSOR_ALT_RED,
        CURSOR_ALT_GREEN,
        CURSOR_ALT_BLUE,
        CURSOR_ALT_ALPHA,

        SCREENSHOT_DIRECTORY,
        SCREENSHOT_FORMAT,
        MAX_SPAWN_RADIUS,
        CURRENT_SPAWN_RADIUS,
        AUTO_CREATE_SPAWN,
        DEFAULT_SPAWNTIME,
        SWITCH_MOUSEBUTTONS,
        DOUBLECLICK_PROPERTIES,
        LISTBOX_EATS_ALL_EVENTS,
        RAW_LIKE_SIMONE,
        COPY_POSITION_FORMAT,

        GOTO_WEBSITE_ON_BOOT,
        INDIRECTORY_INSTALLATION,
        AUTOCHECK_FOR_UPDATES,
        ONLY_ONE_INSTANCE,

        PALETTE_LAYOUT,
        MINIMAP_VISIBLE,
        MINIMAP_LAYOUT,
        MINIMAP_UPDATE_DELAY,
        MINIMAP_VIEW_BOX,
        MINIMAP_EXPORT_DIR,
        TILESET_EXPORT_DIR,
        TOOL_OPTIONS_LAYOUT,
        INGAME_PREVIEW_VISIBLE,
        INGAME_PREVIEW_LAYOUT,
        HOUSE_PALETTE_LAYOUT,
        WINDOW_HEIGHT,
        WINDOW_WIDTH,
        WINDOW_MAXIMIZED,
        REPLACE_TOOL_WINDOW_WIDTH,
        REPLACE_TOOL_WINDOW_HEIGHT,
        WELCOME_DIALOG,

        NUMERICAL_HOTKEYS,
        HOTKEY_0,
        HOTKEY_1,
        HOTKEY_2,
        HOTKEY_3,
        HOTKEY_4,
        HOTKEY_5,
        HOTKEY_6,
        HOTKEY_7,
        HOTKEY_8,
        HOTKEY_9,
        RECENT_FILES,

        RECENT_EDITED_MAP_PATH,
        RECENT_EDITED_MAP_POSITION,

        SHOW_TOOLBAR_STANDARD,
        SHOW_TOOLBAR_BRUSHES,
        SHOW_TOOLBAR_POSITION,
        SHOW_TOOLBAR_SIZES,
        TOOLBAR_STANDARD_LAYOUT,
        TOOLBAR_BRUSHES_LAYOUT,
        TOOLBAR_POSITION_LAYOUT,
        TOOLBAR_SIZES_LAYOUT,

        // add new settings at the end to make sure nothing gets misread
        DRAW_LOCKED_DOOR,
        THEME,
        HIGHLIGHT_LOCKED_DOORS,
        SHOW_LIGHTS,
        SHOW_LIGHT_STR,
        SHOW_TECHNICAL_ITEMS,
        SHOW_WAYPOINTS,

        SHOW_TOWNS,
        ALWAYS_SHOW_ZONES,
        EXT_HOUSE_SHADER,
        EXT_PATHING_SHADER,

        FRAME_RATE_LIMIT,
        SHOW_FPS_COUNTER,

        ANTI_ALIASING,

        ADVANCED_ITEM_FINDER_TYPE_FILTERS,
        ADVANCED_ITEM_FINDER_PROPERTY_FILTERS,
        ADVANCED_ITEM_FINDER_INTERACTION_FILTERS,
        ADVANCED_ITEM_FINDER_VISUAL_FILTERS,
        ADVANCED_ITEM_FINDER_QUERY_TEXT,
        ADVANCED_ITEM_FINDER_SELECTED_KIND,
        ADVANCED_ITEM_FINDER_SELECTED_SERVER_ID,
        ADVANCED_ITEM_FINDER_SELECTED_CREATURE,
        ADVANCED_ITEM_FINDER_WINDOW_X,
        ADVANCED_ITEM_FINDER_WINDOW_Y,
        ADVANCED_ITEM_FINDER_WINDOW_WIDTH,
        ADVANCED_ITEM_FINDER_WINDOW_HEIGHT,
        SHOW_INVALID_TILES,
        SHOW_INVALID_ZONES,

        // Add new settings at the end to preserve enum ordering for persisted settings
        SHOW_MISSING_ITEMS_WARNING,
        VSYNC_MODE,
        FLOOR_VISIBILITY_MODE,
        PALETTE_DYNAMIC_STYLE,
        PALETTE_SORT_KEY,
        PALETTE_SORT_DIR,
        PALETTE_HAS_SORT,
        PALETTE_SHOW_LABELS,
        PALETTE_TILE_SIZE,
        PALETTE_FILTER_ALL,
        PALETTE_FILTER_QUERY,
        HARDWARE_PROFILE_MODE,

        // Zone & Overlay custom colors, opacity, and border appearance
        ZONE_BORDERS_ENABLED,
        ZONE_BORDER_COLOR_R,
        ZONE_BORDER_COLOR_G,
        ZONE_BORDER_COLOR_B,
        ZONE_BORDER_COLOR_A,

        ZONE_PZ_COLOR_R,
        ZONE_PZ_COLOR_G,
        ZONE_PZ_COLOR_B,
        ZONE_PZ_COLOR_A,
        ZONE_PZ_BLEND_MODE,

        ZONE_NOPVP_COLOR_R,
        ZONE_NOPVP_COLOR_G,
        ZONE_NOPVP_COLOR_B,
        ZONE_NOPVP_COLOR_A,
        ZONE_NOPVP_BLEND_MODE,

        ZONE_NOLOGOUT_COLOR_R,
        ZONE_NOLOGOUT_COLOR_G,
        ZONE_NOLOGOUT_COLOR_B,
        ZONE_NOLOGOUT_COLOR_A,
        ZONE_NOLOGOUT_BLEND_MODE,

        ZONE_PVP_COLOR_R,
        ZONE_PVP_COLOR_G,
        ZONE_PVP_COLOR_B,
        ZONE_PVP_COLOR_A,
        ZONE_PVP_BLEND_MODE,

        ZONE_BLOCKING_COLOR_R,
        ZONE_BLOCKING_COLOR_G,
        ZONE_BLOCKING_COLOR_B,
        ZONE_BLOCKING_COLOR_A,
        ZONE_BLOCKING_BLEND_MODE,

        ZONE_SPAWN_COLOR_R,
        ZONE_SPAWN_COLOR_G,
        ZONE_SPAWN_COLOR_B,
        ZONE_SPAWN_COLOR_A,
        ZONE_SPAWN_BLEND_MODE,

        HOUSE_ACTIVE_COLOR_R,
        HOUSE_ACTIVE_COLOR_G,
        HOUSE_ACTIVE_COLOR_B,
        HOUSE_ACTIVE_COLOR_A,
        HOUSE_ACTIVE_BLEND_MODE,

        HOUSE_INACTIVE_COLOR_R,
        HOUSE_INACTIVE_COLOR_G,
        HOUSE_INACTIVE_COLOR_B,
        HOUSE_INACTIVE_COLOR_A,
        HOUSE_INACTIVE_BLEND_MODE,

        ZONE_BORDER_BLEND_MODE,
        CURSOR_BLEND_MODE,
        CURSOR_ALT_BLEND_MODE,

        SHOW_ZONES,

        PALETTE_INDICATOR_DOGEAR,
        PALETTE_INDICATOR_DECAY,
        PALETTE_GRID_SPACING,
        CURSOR_SHOW_OUTLINE,
        RANDOMIZE_DOODADS,
        ADVANCED_ITEM_FINDER_VIEW_MODE,
        ADVANCED_ITEM_FINDER_ICON_SIZE,
        ADVANCED_ITEM_FINDER_GRID_SPACING,
        ADVANCED_ITEM_FINDER_INDICATOR_DOGEAR,
        ADVANCED_ITEM_FINDER_SHOW_LABELS,

        SHOW_TOOLBAR_LIGHT,
        TOOLBAR_LIGHT_LAYOUT,

        BRUSH_ITEMS_LAYOUT,
        BRUSH_ITEMS_SHOW_LABELS,
        BRUSH_ITEMS_INDICATOR_DOGEAR,
        TILE_PROPERTIES_LAYOUT,
        SCRIPTS_MANAGER_LAYOUT,
        PALETTE_ACTIVE_PAGE,
        SHOW_LOAD_WARNINGS_DIALOG,
        SHOW_MISSING_GROUND,
        PALETTE_TOOLTIP_ENABLED,
        PALETTE_TOOLTIP_DELAY_MS,
        PALETTE_TOOLTIP_TILE_SIZE,
        MAP_TOOLTIP_TILE_SIZE,
        UI_TILE_ANIMATION_MODE,
        UI_SPRITE_FILTERING,

        LAST,
    };
    using enum Key;

    // Index of a key in the settings store.
    [[nodiscard]] constexpr size_t Index(Key key) noexcept {
        return static_cast<size_t>(key);
    }

    enum class WaypointStorageFormat : uint32_t {
		OTBM = 0, // Store in binary OTBM (standard / default for TFS, Canary, Crystal Server)
		XML = 1,  // Store in external <map>-waypoint.xml
		BOTH = 2  // Store in both OTBM and external XML
	};
}

class Settings {
public:
	Settings();
	~Settings();

	bool getBoolean(Config::Key key) const;
	int getInteger(Config::Key key) const;
	uint32_t getUnsignedInteger(Config::Key key) const;
	float getFloat(Config::Key key) const;
	std::string getString(Config::Key key) const;

	void setInteger(Config::Key key, int newval);
	void setUnsignedInteger(Config::Key key, uint32_t newval);
	void setFloat(Config::Key key, float newval);
	void setString(Config::Key key, std::string newval);

	using ObserverId = uint64_t;
	using ObserverCallback = std::function<void(Config::Key key)>;

	ObserverId addObserver(ObserverCallback callback);
	void removeObserver(ObserverId id);
	void notifyObservers(Config::Key key);

	toml::table& getTable();
	void setDefaults() {
		IO(DEFAULT);
	}
	void load();
    bool save(bool endoftheworld = false);

public:
	class DynamicValue {
	public:
		DynamicValue() = default;

		std::string str();

	private:
		std::variant<std::monostate, int, uint32_t, float, std::string> val;

		friend class Settings;
	};

private:
	enum IOMode {
		DEFAULT,
		LOAD,
		SAVE,
	};
    bool IO(IOMode mode);
    std::vector<DynamicValue> store;

	struct ObserverEntry {
		ObserverId id;
		ObserverCallback callback;
	};
	std::vector<ObserverEntry> observers_;
	ObserverId next_observer_id_ = 1;
};

extern Settings g_settings;

#endif
