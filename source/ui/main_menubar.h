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

#ifndef RME_MAIN_BAR_H_
#define RME_MAIN_BAR_H_

#include <wx/docview.h>
#include <memory>
#include <unordered_map>
#include <string_view>
#include "ui/managers/recent_files_manager.h"

namespace MenuBar {
	struct Action;

    // Scoped (#1161): no implicit conversion to an integer. `using enum` keeps the short `MenuBar::NAME` spelling.
    enum class ActionID : int {
        NEW,
        OPEN,
        SAVE,
        SAVE_AS,
        SAVE_AS_GZIP,
        GENERATE_MAP,
        CLOSE,
        IMPORT_MAP,
        IMPORT_MONSTERS,
        IMPORT_MINIMAP,

        EXPORT_MINIMAP,
        RELOAD_DATA,
        RECENT_FILES,
        PREFERENCES,
        CLIENT_CONFIG,
        EXIT,
        UNDO,
        REDO,
        FIND_ITEM,
        REPLACE_ITEMS,
        SEARCH_ON_MAP_EVERYTHING,
        SEARCH_ON_MAP_UNIQUE,
        SEARCH_ON_MAP_ACTION,
        SEARCH_ON_MAP_CONTAINER,
        SEARCH_ON_MAP_WRITEABLE,
        SEARCH_ON_MAP_TELEPORT,
        SEARCH_ON_MAP_CREATURE,
        SEARCH_ON_MAP_PICKUPABLE,
        SEARCH_ON_MAP_MISSING_GROUND,
        SEARCH_ON_SELECTION_EVERYTHING,
        SEARCH_ON_SELECTION_UNIQUE,
        SEARCH_ON_SELECTION_ACTION,
        SEARCH_ON_SELECTION_CONTAINER,
        SEARCH_ON_SELECTION_WRITEABLE,
        SEARCH_ON_SELECTION_TELEPORT,
        SEARCH_ON_SELECTION_CREATURE,
        SEARCH_ON_SELECTION_PICKUPABLE,
        SEARCH_ON_SELECTION_ITEM,
        REPLACE_ON_SELECTION_ITEMS,
        REMOVE_ON_SELECTION_ITEM,
        SELECT_MODE_COMPENSATE,
        SELECT_MODE_CURRENT,
        SELECT_MODE_LOWER,
        SELECT_MODE_VISIBLE,
        SELECT_METHOD_STANDARD,
        SELECT_METHOD_PIXEL_PERFECT,
        SELECT_MAGIC_WAND_VIEWPORT,
        SELECT_MAGIC_WAND_NEIGHBOUR,
        AUTOMAGIC,
        BORDERIZE_SELECTION,
        BORDERIZE_MAP,
        RANDOMIZE_SELECTION,
        RANDOMIZE_MAP,
        GOTO_PREVIOUS_POSITION,
        GOTO_POSITION,
        JUMP_TO_BRUSH,
        JUMP_TO_ITEM_BRUSH,
        CLEAR_INVALID_HOUSES,
        CLEAR_MODIFIED_STATE,
        CUT,
        COPY,
        PASTE,
        EDIT_TOWNS,
        EDIT_ITEMS,
        EDIT_MONSTERS,
        MAP_CLEANUP,
        MAP_CLEAN_INVALID_ZONES,
        MAP_REMOVE_ITEMS,
        MAP_REMOVE_UNREACHABLE_TILES,
        MAP_CLEAN_HOUSE_ITEMS,
        MAP_PROPERTIES,
        MAP_STATISTICS,
        MAP_VALIDATE_SPAWNS,
        VIEW_TOOLBARS_BRUSHES,
        VIEW_TOOLBARS_POSITION,
        VIEW_TOOLBARS_SIZES,
        VIEW_TOOLBARS_STANDARD,
        VIEW_TOOLBARS_LIGHT,
        NEW_VIEW,
        TOGGLE_FULLSCREEN,
        ZOOM_IN,
        ZOOM_OUT,
        ZOOM_NORMAL,
        SHOW_SHADE,
        SHOW_ALL_FLOORS,
        SHOW_ALL_FLOORS_CLIENT,
        SHOW_ALL_FLOORS_ALL,
        GHOST_ITEMS,
        GHOST_HIGHER_FLOORS,
        HIGHLIGHT_ITEMS,
        HIGHLIGHT_LOCKED_DOORS,
        SHOW_INGAME_BOX,
        SHOW_LIGHTS,
        SHOW_LIGHT_STR,
        SHOW_TECHNICAL_ITEMS,
        SHOW_INVALID_TILES,
        SHOW_INVALID_ZONES,
        SHOW_MISSING_GROUND,
        SHOW_WAYPOINTS,
        SHOW_GRID,
        SHOW_EXTRA,
        SHOW_CREATURES,
        SHOW_SPAWNS,
        SHOW_SPECIAL,
        SHOW_AS_MINIMAP,
        SHOW_ONLY_COLORS,
        SHOW_ONLY_MODIFIED,
        SHOW_HOUSES,
        SHOW_ZONES,
        SHOW_PATHING,
        SHOW_TOOLTIPS,
        SHOW_PREVIEW,
        SHOW_WALL_HOOKS,
        SHOW_TOWNS,
        ALWAYS_SHOW_ZONES,
        EXT_HOUSE_SHADER,
        EXT_PATHING_SHADER,
        WIN_MINIMAP,
        WIN_TOOL_OPTIONS,
        WIN_INGAME_PREVIEW,
        WIN_BRUSH_ITEMS,
        WIN_TILE_PROPERTIES,
        WIN_SEARCH_RESULTS,
        NEW_PALETTE,
        SHOW_PALETTE,
        SELECT_HOUSE,
        SELECT_WAYPOINT,
        TAKE_SCREENSHOT,
        LIVE_START,
        LIVE_JOIN,
        LIVE_CLOSE,
        FLOOR_0,
        FLOOR_1,
        FLOOR_2,
        FLOOR_3,
        FLOOR_4,
        FLOOR_5,
        FLOOR_6,
        FLOOR_7,
        FLOOR_8,
        FLOOR_9,
        FLOOR_10,
        FLOOR_11,
        FLOOR_12,
        FLOOR_13,
        FLOOR_14,
        FLOOR_15,
        DEBUG_VIEW_DAT,
        MISSING_ITEMS_REPORT,
        EXTENSIONS,
        GOTO_WEBSITE,
        ABOUT,

        SCRIPTS_MANAGER,
        SCRIPTS_OPEN_FOLDER,
        SCRIPTS_RELOAD,

        UI_TILE_ANIMATION_ALWAYS,
        UI_TILE_ANIMATION_ON_HOVER,
        UI_TILE_ANIMATION_OFF,
    };
    using enum ActionID;

    // The action's offset from MAIN_FRAME_MENU (its wx menu id is MAIN_FRAME_MENU + this).
    [[nodiscard]] constexpr int Offset(ActionID id) noexcept {
        return static_cast<int>(id);
    }

    // FLOOR_0 .. FLOOR_15 for a floor number 0..15 (callers pass a valid floor).
    [[nodiscard]] constexpr ActionID FloorAction(int floor) noexcept {
        return static_cast<ActionID>(static_cast<int>(FLOOR_0) + floor);
    }
    // FloorAction relies on the floor actions being consecutive.
    static_assert(Offset(FLOOR_15) == Offset(FLOOR_0) + 15);
}

class MainFrame;
class SearchHandler;
class ViewSettingsHandler;
class MapActionsHandler;
class FileMenuHandler;
class NavigationMenuHandler;
class PaletteMenuHandler;
class ScriptMenuHandler;

class MainMenuBar : public wxEvtHandler {
	friend class MenuBarLoader;
	friend class MenuBarActionManager;

public:
	MainMenuBar(MainFrame* frame);
	~MainMenuBar() override;

	bool Load(const FileName& filename, std::vector<std::string>& warnings, wxString& error);
	void Update();
	void LoadValues();
	void UpdateFloorMenu(); // Only concerns the floor menu

	RecentFilesManager recentFilesManager;

	void EnableItem(MenuBar::ActionID id, bool enable);
	void CheckItem(MenuBar::ActionID id, bool check);
	bool IsItemChecked(MenuBar::ActionID id) const;

	// Handlers
	void OnNew(wxCommandEvent& event);
	void OnOpen(wxCommandEvent& event);
	void OnSave(wxCommandEvent& event);
	void OnSaveAs(wxCommandEvent& event);
	void OnSaveAsGzip(wxCommandEvent& event);
	void OnClose(wxCommandEvent& event);
	void OnQuit(wxCommandEvent& event);
	void OnGenerateMap(wxCommandEvent& event);

	void OnImportMap(wxCommandEvent& event);
	void OnImportMonsterData(wxCommandEvent& event);
	void OnImportMinimap(wxCommandEvent& event);

	void OnExportMinimap(wxCommandEvent& event);
	void OnReloadDataFiles(wxCommandEvent& event); // RELOAD_DATA
	void OnMissingItemsReport(wxCommandEvent& event);
	void OnPreferences(wxCommandEvent& event);
    void OnClientConfig(wxCommandEvent& event);
    void OnListExtensions(wxCommandEvent& event);
    void OnGotoWebsite(wxCommandEvent& event);
    void OnAbout(wxCommandEvent& event);

	// Edit
	void OnUndo(wxCommandEvent& event);
	void OnRedo(wxCommandEvent& event);

	void OnSearchForItem(wxCommandEvent& event);
	void OnReplaceItems(wxCommandEvent& event);
	void OnSearchForStuffOnMap(wxCommandEvent& event);
	void OnSearchForUniqueOnMap(wxCommandEvent& event);
	void OnSearchForActionOnMap(wxCommandEvent& event);
	void OnSearchForContainerOnMap(wxCommandEvent& event);
	void OnSearchForWriteableOnMap(wxCommandEvent& event);
	void OnSearchForTeleportOnMap(wxCommandEvent& event);
	void OnSearchForCreatureOnMap(wxCommandEvent& event);
	void OnSearchForPickupableOnMap(wxCommandEvent& event);
	void OnSearchForMissingGroundOnMap(wxCommandEvent& event);
	void OnSearchForStuffOnSelection(wxCommandEvent& event);
	void OnSearchForUniqueOnSelection(wxCommandEvent& event);
	void OnSearchForActionOnSelection(wxCommandEvent& event);
	void OnSearchForContainerOnSelection(wxCommandEvent& event);
	void OnSearchForWriteableOnSelection(wxCommandEvent& event);
	void OnSearchForTeleportOnSelection(wxCommandEvent& event);
	void OnSearchForCreatureOnSelection(wxCommandEvent& event);
	void OnSearchForPickupableOnSelection(wxCommandEvent& event);
	void OnSearchForItemOnSelection(wxCommandEvent& event);
	void OnReplaceItemsOnSelection(wxCommandEvent& event);
	void OnRemoveItemOnSelection(wxCommandEvent& event);

	void OnSelectionTypeChange(wxCommandEvent& event);
	void OnSelectionMethodChange(wxCommandEvent& event);
	void OnMagicWandModeChange(wxCommandEvent& event);
	void OnUITileAnimationModeChange(wxCommandEvent& event);

	void OnCopy(wxCommandEvent& event);
	void OnCut(wxCommandEvent& event);
	void OnPaste(wxCommandEvent& event);

	void OnToggleAutomagic(wxCommandEvent& event);

	void OnBorderizeSelection(wxCommandEvent& event);
	void OnBorderizeMap(wxCommandEvent& event);
	void OnRandomizeSelection(wxCommandEvent& event);
	void OnRandomizeMap(wxCommandEvent& event);

	void OnGotoPreviousPosition(wxCommandEvent& event);
	void OnGotoPosition(wxCommandEvent& event);
	void OnJumpToBrush(wxCommandEvent& event);
	void OnJumpToItemBrush(wxCommandEvent& event);

	void OnMapRemoveItems(wxCommandEvent& event);
	void OnMapRemoveUnreachable(wxCommandEvent& event);
	void OnClearHouseTiles(wxCommandEvent& event);
	void OnClearModifiedState(wxCommandEvent& event);
	void OnMapCleanHouseItems(wxCommandEvent& event);

	void OnMapEditTowns(wxCommandEvent& event);
	void OnMapEditItems(wxCommandEvent& event);
	void OnMapEditMonsters(wxCommandEvent& event);

	void OnMapStatistics(wxCommandEvent& event);
	void OnMapValidateSpawns(wxCommandEvent& event);
	void OnMapCleanup(wxCommandEvent& event);
	void OnMapCleanInvalidZones(wxCommandEvent& event);
	void OnMapProperties(wxCommandEvent& event);

	void OnToolbars(wxCommandEvent& event);
	void OnNewView(wxCommandEvent& event);
	void OnToggleFullscreen(wxCommandEvent& event);

	void OnZoomIn(wxCommandEvent& event);
	void OnZoomOut(wxCommandEvent& event);
	void OnZoomNormal(wxCommandEvent& event);

	void OnTakeScreenshot(wxCommandEvent& event);

	void OnChangeViewSettings(wxCommandEvent& event);
	void OnChangeFloor(wxCommandEvent& event);

	void OnMinimapWindow(wxCommandEvent& event);
	void OnToolOptionsWindow(wxCommandEvent& event);
	void OnIngamePreviewWindow(wxCommandEvent& event);
	void OnBrushItemsWindow(wxCommandEvent& event);
	void OnTilePropertiesWindow(wxCommandEvent& event);
	void OnSearchResultsWindow(wxCommandEvent& event);
	void OnNewPalette(wxCommandEvent& event);
	void OnShowPalette(wxCommandEvent& event);
	void OnSelectHousePalette(wxCommandEvent& event);
	void OnSelectWaypointPalette(wxCommandEvent& event);

	void OnStartLive(wxCommandEvent& event);
	void OnJoinLive(wxCommandEvent& event);
	void OnCloseLive(wxCommandEvent& event);

	void OnScriptsOpenFolder(wxCommandEvent& event);
	void OnScriptsReload(wxCommandEvent& event);
	void OnScriptsManager(wxCommandEvent& event);

	void OnDebugViewDat(wxCommandEvent& event);

	void OnOpenRecent(wxCommandEvent& event);

	bool checking_programmaticly;

protected:
	MainFrame* frame;
	wxMenuBar* menubar;

	// Used so that calling Check on menu items don't trigger events (avoids infinite recursion)
	// bool checking_programmaticly; // Already defined as public

	std::unordered_map<MenuBar::ActionID, std::list<wxMenuItem*>> items;

	std::unordered_map<std::string, std::unique_ptr<MenuBar::Action>> actions;

	SearchHandler* searchHandler;
	ViewSettingsHandler* viewSettingsHandler;
	MapActionsHandler* mapActionsHandler;
	FileMenuHandler* fileMenuHandler;
	NavigationMenuHandler* navigationMenuHandler;
	PaletteMenuHandler* paletteMenuHandler;

public:
	ScriptMenuHandler* scriptMenuHandler;

	void LoadScriptsMenu() const;
	void RefreshScriptsMenu() const;
};

namespace MenuBar {
	struct Action {
		Action() :
			id(NEW), kind(wxITEM_NORMAL) { }
		Action(std::string_view s, ActionID id, wxItemKind kind, wxCommandEventFunction handler) :
			id(id), setting(0), name(s), kind(kind), handler(handler) { }
		Action(std::string_view s, std::string_view iconPath, ActionID id, wxItemKind kind, wxCommandEventFunction handler) :
			id(id), setting(0), name(s), icon(iconPath), kind(kind), handler(handler) { }

		ActionID id;
		int setting;
		std::string name;
		std::string icon;
		wxItemKind kind;
		wxCommandEventFunction handler;
	};
}

#endif
