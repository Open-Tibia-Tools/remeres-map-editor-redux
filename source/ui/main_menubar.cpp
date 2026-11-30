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

#include "app/main.h"

#include "ui/brush_items/brush_items_window.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"
#include "ui/main_menubar.h"
#include "ui/managers/search_manager.h"
#include "ui/numbertextctrl.h"
#include "ui/tile_properties/tile_properties_panel.h"
#include "ui/tool_options_window.h"

#include "map/map_statistics.h"
#include "map/map_search.h"
#include "ui/managers/recent_files_manager.h"
#include "ui/map/map_properties_window.h"

#include "ui/about_window.h"
#include "ui/dat_debug_view.h"
#include "ui/menubar_loader.h"
#include "ui/map_statistics_dialog.h"
#include "rendering/core/floor_visibility_mode.h"
#include "ui/live_dialogs.h"

#include "ui/extension_window.h"
#include "ui/find_item_window.h"
#include "ui/menubar/script_menu_handler.h"
#include "ui/result_window.h"

#include "ui/menubar/search_handler.h"
#include "ui/menubar/view_settings_handler.h"
#include "ui/menubar/map_actions_handler.h"
#include "ui/menubar/file_menu_handler.h"
#include "ui/menubar/navigation_menu_handler.h"
#include "ui/menubar/palette_menu_handler.h"
#include "ui/menubar/menubar_action_manager.h"
#include "ingame_preview/ingame_preview_manager.h"
#include "ui/dialogs/keyboard_shortcuts_dialog.h"

#include <algorithm>
#include <optional>
#include <wx/accel.h>
#include <wx/chartype.h>

#include "editor/editor.h"
#include "game/materials.h"
#include "live/live_client.h"
#include "editor/action_queue.h"

#include "editor/operations/search_operations.h"
#include "editor/operations/clean_operations.h"

MainMenuBar::MainMenuBar(MainFrame* frame) :
	frame(frame) {
	using namespace MenuBar;
	checking_programmaticly = false;

	searchHandler = new SearchHandler(frame);
	viewSettingsHandler = new ViewSettingsHandler(this);
	mapActionsHandler = new MapActionsHandler(frame);
	fileMenuHandler = new FileMenuHandler(frame, this);
	navigationMenuHandler = new NavigationMenuHandler(frame, this);
	paletteMenuHandler = new PaletteMenuHandler(frame, this);
	scriptMenuHandler = new ScriptMenuHandler(frame);

	MenuBarActionManager::RegisterActions(this, actions);

	// Don't use a custom deleter that deletes us back!
	// MainFrame owns MainMenuBar via std::unique_ptr.
	menubar = new wxMenuBar();
	frame->SetMenuBar(menubar);

	// Tie all events to this handler!

	for (const auto& [name, action] : actions) {
		frame->Bind(wxEVT_MENU, action->handler, this, MAIN_FRAME_MENU + action->id);
	}
	for (size_t i = 0; i < 10; ++i) {
		frame->Bind(wxEVT_MENU, &MainMenuBar::OnOpenRecent, this, recentFilesManager.GetBaseId() + i);
	}
}

MainMenuBar::~MainMenuBar() {
	// Don't need to delete menubar, it's owned by the frame

	delete searchHandler;
	delete viewSettingsHandler;
	delete mapActionsHandler;
	delete fileMenuHandler;
	delete navigationMenuHandler;
	delete paletteMenuHandler;
	delete scriptMenuHandler;
}

void MainMenuBar::EnableItem(MenuBar::ActionID id, bool enable) {
	auto fi = items.find(id);
	if (fi == items.end()) {
		return;
	}

	std::list<wxMenuItem*>& li = fi->second;

	for (std::list<wxMenuItem*>::iterator i = li.begin(); i != li.end(); ++i) {
		(*i)->Enable(enable);
	}
}

void MainMenuBar::CheckItem(MenuBar::ActionID id, bool enable) {
	auto fi = items.find(id);
	if (fi == items.end()) {
		return;
	}

	std::list<wxMenuItem*>& li = fi->second;

	checking_programmaticly = true;
	for (std::list<wxMenuItem*>::iterator i = li.begin(); i != li.end(); ++i) {
		(*i)->Check(enable);
	}
	checking_programmaticly = false;
}


bool MainMenuBar::IsItemChecked(MenuBar::ActionID id) const {
	auto fi = items.find(id);
	if (fi == items.end()) {
		return false;
	}

	const std::list<wxMenuItem*>& li = fi->second;

	for (std::list<wxMenuItem*>::const_iterator i = li.begin(); i != li.end(); ++i) {
		if ((*i)->IsChecked()) {
			return true;
		}
	}

	return false;
}

void MainMenuBar::Update() {
	using namespace MenuBar;
	// This updates all buttons and sets them to proper enabled/disabled state

	paletteMenuHandler->RefreshPaletteMenu();
	MenuBarActionManager::UpdateState(this);
	UpdateFloorMenu();
}

void MainMenuBar::LoadValues() {
	viewSettingsHandler->LoadValues();
}

void MainMenuBar::UpdateFloorMenu() {
	// this will have to be changed if you want to have more floors
	// see MAKE_ACTION(FLOOR_0, wxITEM_RADIO, OnChangeFloor);
	if (MAP_MAX_LAYER < 16) {
		if (g_gui.IsEditorOpen()) {
			for (int i = 0; i < MAP_LAYERS; ++i) {
				CheckItem(MenuBar::ActionID(MenuBar::FLOOR_0 + i), false);
			}
			CheckItem(MenuBar::ActionID(MenuBar::FLOOR_0 + g_gui.GetCurrentFloor()), true);
		}
	}

	const bool show_all_floors = g_settings.getBoolean(Config::SHOW_ALL_FLOORS);
	const auto floor_visibility_mode = SanitizeFloorVisibilityMode(g_settings.getInteger(Config::FLOOR_VISIBILITY_MODE));
	CheckItem(MenuBar::SHOW_ALL_FLOORS, show_all_floors);
	CheckItem(MenuBar::SHOW_ALL_FLOORS_CLIENT, show_all_floors && floor_visibility_mode == FloorVisibilityMode::ClientVisible);
	CheckItem(MenuBar::SHOW_ALL_FLOORS_ALL, show_all_floors && floor_visibility_mode == FloorVisibilityMode::AllVisible);
}

bool MainMenuBar::Load(const FileName& path, std::vector<std::string>& warnings, wxString& error) {
	shortcut_overrides = ReadShortcutOverrides(g_settings.getTable(), warnings);
	shortcut_entries.clear();
	if (MenuBarLoader::Load(path, menubar, this, items, actions, recentFilesManager, warnings, error)) {
		// An action listed in two menus shows the same shortcut in both.
		ApplyShortcutOverrides(shortcut_overrides);
		Update();
		LoadValues();
		return true;
	}
	return false;
}

// LoadItem moved to MenuBarLoader

// LoadItem moved to MenuBarLoader

void MainMenuBar::RegisterShortcutEntry(const std::string& action, MenuBar::ActionID id, const std::string& menu_path, const std::string& default_shortcut) {
	// An action listed twice in menubar.xml shares one shortcut; the first place names it.
	if (std::ranges::any_of(shortcut_entries, [&](const MenuBar::ShortcutEntry& entry) { return entry.action == action; })) {
		return;
	}
	shortcut_entries.push_back(MenuBar::ShortcutEntry { .action = action, .id = id, .menu_path = menu_path, .default_shortcut = default_shortcut });
}

rme::ui::shortcuts::ShortcutOverrides MainMenuBar::ReadShortcutOverrides(const toml::table& root, std::vector<std::string>& warnings) {
	rme::ui::shortcuts::ReadResult read = rme::ui::shortcuts::ReadOverrides(root);
	warnings.insert(warnings.end(), read.warnings.begin(), read.warnings.end());
	const std::vector<std::string> invalid = rme::ui::shortcuts::DropInvalidShortcuts(read.overrides, &MainMenuBar::IsValidShortcut);
	warnings.insert(warnings.end(), invalid.begin(), invalid.end());
	return std::move(read.overrides);
}

bool MainMenuBar::IsValidShortcut(const std::string& shortcut) {
	// wxAcceleratorEntry::Create reads the text after a tab, as in a menu label.
	std::unique_ptr<wxAcceleratorEntry> entry(wxAcceleratorEntry::Create("\t" + wxstr(shortcut)));
	return entry != nullptr;
}

void MainMenuBar::ApplyShortcutOverrides(rme::ui::shortcuts::ShortcutOverrides overrides) {
	shortcut_overrides = std::move(overrides);
	for (const MenuBar::ShortcutEntry& entry : shortcut_entries) {
		const auto found = items.find(entry.id);
		if (found == items.end()) {
			continue;
		}
		const std::string shortcut = rme::ui::shortcuts::EffectiveShortcut(shortcut_overrides, entry.action, entry.default_shortcut);
		for (wxMenuItem* item : found->second) {
			// Setting the label also rebuilds the frame's accelerator table.
			const wxString base = item->GetItemLabel().BeforeFirst('\t');
			item->SetItemLabel(shortcut.empty() ? base : base + "\t" + wxstr(shortcut));
		}
	}
}

void MainMenuBar::OnKeyboardShortcuts(wxCommandEvent& WXUNUSED(event)) {
	// Start from the shortcuts on disk, so the dialog shows and checks the ones another
	// editor instance saved meanwhile. Their warnings were reported when that instance loaded them.
	if (const std::optional<toml::table> on_disk = g_settings.readSavedTable()) {
		rme::ui::shortcuts::CopySavedSection(g_settings.getTable(), *on_disk);
		std::vector<std::string> ignored;
		ApplyShortcutOverrides(ReadShortcutOverrides(g_settings.getTable(), ignored));
	}

	std::vector<rme::ui::shortcuts::ShortcutCommand> commands;
	commands.reserve(shortcut_entries.size());
	for (const MenuBar::ShortcutEntry& entry : shortcut_entries) {
		commands.push_back({ .action = entry.action, .menu_path = entry.menu_path, .default_shortcut = entry.default_shortcut });
	}
	KeyboardShortcutsDialog dialog(frame, std::move(commands), shortcut_overrides);
	if (dialog.ShowModal() != wxID_OK) {
		return;
	}

	// Only what the user changed in the dialog is written. The save puts it on top of the
	// [shortcuts] section on disk: another editor instance may have saved shortcuts meanwhile.
	const rme::ui::shortcuts::ShortcutChanges changes = rme::ui::shortcuts::DiffOverrides(shortcut_overrides, dialog.GetOverrides());
	if (changes.empty()) {
		return;
	}
	toml::table& table = g_settings.getTable();
	const toml::table previous = table;
	const bool saved = g_settings.saveWith([&changes](toml::table& root) { rme::ui::shortcuts::ApplyChanges(root, changes); });
	if (!saved) {
		table = previous;
		DialogUtil::PopupDialog(frame, "Keyboard Shortcuts", "Could not save the shortcuts to config.toml. Check that the file can be written.", wxOK | wxICON_ERROR);
		return;
	}
	// The ignored entries were reported when the editor started.
	std::vector<std::string> ignored;
	ApplyShortcutOverrides(ReadShortcutOverrides(table, ignored));
}

void MainMenuBar::OnNew(wxCommandEvent& event) {
	fileMenuHandler->OnNew(event);
}

void MainMenuBar::OnGenerateMap(wxCommandEvent& event) {
	fileMenuHandler->OnGenerateMap(event);
}

void MainMenuBar::OnOpenRecent(wxCommandEvent& event) {
	FileName fn(recentFilesManager.GetFile(event.GetId() - recentFilesManager.GetBaseId()));
	frame->LoadMap(fn);
}

void MainMenuBar::OnOpen(wxCommandEvent& event) {
	fileMenuHandler->OnOpen(event);
}

void MainMenuBar::OnClose(wxCommandEvent& event) {
	fileMenuHandler->OnClose(event);
}

void MainMenuBar::OnSave(wxCommandEvent& event) {
	fileMenuHandler->OnSave(event);
}

void MainMenuBar::OnSaveAs(wxCommandEvent& event) {
	fileMenuHandler->OnSaveAs(event);
}

void MainMenuBar::OnSaveAsGzip(wxCommandEvent& event) {
	fileMenuHandler->OnSaveAsGzip(event);
}

void MainMenuBar::OnPreferences(wxCommandEvent& event) {
	fileMenuHandler->OnPreferences(event);
}

void MainMenuBar::OnClientConfig(wxCommandEvent& event)
{
    fileMenuHandler->OnClientConfig(event);
}

void MainMenuBar::OnQuit(wxCommandEvent& event) {
	fileMenuHandler->OnQuit(event);
}

void MainMenuBar::OnImportMap(wxCommandEvent& event) {
	fileMenuHandler->OnImportMap(event);
}

void MainMenuBar::OnImportMonsterData(wxCommandEvent& event) {
	fileMenuHandler->OnImportMonsterData(event);
}

void MainMenuBar::LoadScriptsMenu() const {
	if (scriptMenuHandler) {
		wxMenu* parentMenu = nullptr;
		int menuIndex = menubar->FindMenu("Scripts");
		if (menuIndex != wxNOT_FOUND) {
			parentMenu = menubar->GetMenu(menuIndex);
		}
		
		if (parentMenu) {
			scriptMenuHandler->LoadScriptsMenu(parentMenu);
		}
	}
}

void MainMenuBar::RefreshScriptsMenu() const {
	if (scriptMenuHandler) {
		LoadScriptsMenu();
	}
}

void MainMenuBar::OnImportMinimap(wxCommandEvent& event) {
	fileMenuHandler->OnImportMinimap(event);
}

void MainMenuBar::OnExportMinimap(wxCommandEvent& event) {
	fileMenuHandler->OnExportMinimap(event);
}

void MainMenuBar::OnDebugViewDat(wxCommandEvent& event) {
	wxDialog dlg(frame, wxID_ANY, "Debug .dat file", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
	new DatDebugView(&dlg);
	dlg.ShowModal();
}

void MainMenuBar::OnReloadDataFiles(wxCommandEvent& event) {
	fileMenuHandler->OnReloadDataFiles(event);
}

void MainMenuBar::OnMissingItemsReport(wxCommandEvent& event) {
	fileMenuHandler->OnMissingItemsReport(event);
}

void MainMenuBar::OnListExtensions(wxCommandEvent& event) {
	fileMenuHandler->OnListExtensions(event);
}

void MainMenuBar::OnGotoWebsite(wxCommandEvent& event) {
	fileMenuHandler->OnGotoWebsite(event);
}

void MainMenuBar::OnAbout(wxCommandEvent& event) {
	fileMenuHandler->OnAbout(event);
}

void MainMenuBar::OnUndo(wxCommandEvent& WXUNUSED(event)) {
	g_gui.DoUndo();
}

void MainMenuBar::OnRedo(wxCommandEvent& WXUNUSED(event)) {
	g_gui.DoRedo();
}

void MainMenuBar::OnSearchForItem(wxCommandEvent& event) {
	searchHandler->OnSearchForItem(event);
}

void MainMenuBar::OnReplaceItems(wxCommandEvent& event) {
	searchHandler->OnReplaceItems(event);
}

void MainMenuBar::OnSearchForStuffOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForStuffOnMap(event);
}

void MainMenuBar::OnSearchForUniqueOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForUniqueOnMap(event);
}

void MainMenuBar::OnSearchForActionOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForActionOnMap(event);
}

void MainMenuBar::OnSearchForContainerOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForContainerOnMap(event);
}

void MainMenuBar::OnSearchForWriteableOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForWriteableOnMap(event);
}

void MainMenuBar::OnSearchForTeleportOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForTeleportOnMap(event);
}

void MainMenuBar::OnSearchForCreatureOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForCreatureOnMap(event);
}

void MainMenuBar::OnSearchForPickupableOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForPickupableOnMap(event);
}

void MainMenuBar::OnSearchForMissingGroundOnMap(wxCommandEvent& event) {
	searchHandler->OnSearchForMissingGroundOnMap(event);
}

void MainMenuBar::OnSearchForStuffOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForStuffOnSelection(event);
}

void MainMenuBar::OnSearchForUniqueOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForUniqueOnSelection(event);
}

void MainMenuBar::OnSearchForActionOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForActionOnSelection(event);
}

void MainMenuBar::OnSearchForContainerOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForContainerOnSelection(event);
}

void MainMenuBar::OnSearchForWriteableOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForWriteableOnSelection(event);
}

void MainMenuBar::OnSearchForTeleportOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForTeleportOnSelection(event);
}

void MainMenuBar::OnSearchForCreatureOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForCreatureOnSelection(event);
}

void MainMenuBar::OnSearchForPickupableOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForPickupableOnSelection(event);
}

void MainMenuBar::OnSearchForItemOnSelection(wxCommandEvent& event) {
	searchHandler->OnSearchForItemOnSelection(event);
}

void MainMenuBar::OnReplaceItemsOnSelection(wxCommandEvent& event) {
	searchHandler->OnReplaceItemsOnSelection(event);
}

void MainMenuBar::OnRemoveItemOnSelection(wxCommandEvent& event) {
	searchHandler->OnRemoveItemOnSelection(event);
}

void MainMenuBar::OnSelectionTypeChange(wxCommandEvent& event) {
	viewSettingsHandler->OnSelectionTypeChange(event);
}

void MainMenuBar::OnSelectionMethodChange(wxCommandEvent& event) {
	viewSettingsHandler->OnSelectionMethodChange(event);
}

void MainMenuBar::OnMagicWandModeChange(wxCommandEvent& event) {
	viewSettingsHandler->OnMagicWandModeChange(event);
}

void MainMenuBar::OnCopy(wxCommandEvent& WXUNUSED(event)) {
	g_gui.DoCopy();
}

void MainMenuBar::OnCut(wxCommandEvent& WXUNUSED(event)) {
	g_gui.DoCut();
}

void MainMenuBar::OnPaste(wxCommandEvent& WXUNUSED(event)) {
    if (NumberTextCtrl* focused = dynamic_cast<NumberTextCtrl*>(wxWindow::FindFocus())) {
        focused->Paste();
        return;
    }
    g_gui.PreparePaste();
}

void MainMenuBar::OnToggleAutomagic(wxCommandEvent& event) {
	viewSettingsHandler->OnToggleAutomagic(event);
}

void MainMenuBar::OnBorderizeSelection(wxCommandEvent& event) {
	mapActionsHandler->OnBorderizeSelection(event);
}

void MainMenuBar::OnBorderizeMap(wxCommandEvent& event) {
	mapActionsHandler->OnBorderizeMap(event);
}

void MainMenuBar::OnRandomizeSelection(wxCommandEvent& event) {
	mapActionsHandler->OnRandomizeSelection(event);
}

void MainMenuBar::OnRandomizeMap(wxCommandEvent& event) {
	mapActionsHandler->OnRandomizeMap(event);
}

void MainMenuBar::OnJumpToBrush(wxCommandEvent& event) {
	navigationMenuHandler->OnJumpToBrush(event);
}

void MainMenuBar::OnJumpToItemBrush(wxCommandEvent& event) {
	navigationMenuHandler->OnJumpToItemBrush(event);
}

void MainMenuBar::OnGotoPreviousPosition(wxCommandEvent& event) {
	navigationMenuHandler->OnGotoPreviousPosition(event);
}

void MainMenuBar::OnGotoPosition(wxCommandEvent& event) {
	navigationMenuHandler->OnGotoPosition(event);
}

void MainMenuBar::OnMapRemoveItems(wxCommandEvent& event) {
	mapActionsHandler->OnMapRemoveItems(event);
}

void MainMenuBar::OnMapRemoveUnreachable(wxCommandEvent& event) {
	mapActionsHandler->OnMapRemoveUnreachable(event);
}

void MainMenuBar::OnClearHouseTiles(wxCommandEvent& event) {
	mapActionsHandler->OnClearHouseTiles(event);
}

void MainMenuBar::OnClearModifiedState(wxCommandEvent& event) {
	mapActionsHandler->OnClearModifiedState(event);
}

void MainMenuBar::OnMapCleanHouseItems(wxCommandEvent& event) {
	mapActionsHandler->OnMapCleanHouseItems(event);
}

void MainMenuBar::OnMapEditTowns(wxCommandEvent& WXUNUSED(event)) {
	g_gui.SelectPalettePage("Town");
}

void MainMenuBar::OnMapEditItems(wxCommandEvent& WXUNUSED(event)) {
	;
}

void MainMenuBar::OnMapEditMonsters(wxCommandEvent& WXUNUSED(event)) {
	;
}

void MainMenuBar::OnMapStatistics(wxCommandEvent& WXUNUSED(event)) {
	MapStatisticsDialog::Show(frame);
}

void MainMenuBar::OnMapValidateSpawns(wxCommandEvent& event) {
	mapActionsHandler->OnMapValidateSpawns(event);
}

void MainMenuBar::OnMapCleanup(wxCommandEvent& event) {
	mapActionsHandler->OnMapCleanup(event);
}

void MainMenuBar::OnMapCleanInvalidZones(wxCommandEvent& event) {
	mapActionsHandler->OnMapCleanInvalidZones(event);
}

void MainMenuBar::OnMapProperties(wxCommandEvent& WXUNUSED(event)) {
	wxDialog* properties = new MapPropertiesWindow(
		frame,
		static_cast<MapTab*>(g_gui.GetCurrentTab()),
		*g_gui.GetCurrentEditor()
	);

	if (properties->ShowModal() == 0) {
		// FAIL!
		g_gui.CloseAllEditors();
	}
	properties->Destroy();
}

void MainMenuBar::OnToolbars(wxCommandEvent& event) {
	viewSettingsHandler->OnToolbars(event);
}

void MainMenuBar::OnNewView(wxCommandEvent& WXUNUSED(event)) {
	g_gui.NewMapView();
}

void MainMenuBar::OnToggleFullscreen(wxCommandEvent& WXUNUSED(event)) {
	if (frame->IsFullScreen()) {
		frame->ShowFullScreen(false);
	} else {
		frame->ShowFullScreen(true, wxFULLSCREEN_NOBORDER | wxFULLSCREEN_NOCAPTION);
	}
}

void MainMenuBar::OnTakeScreenshot(wxCommandEvent& WXUNUSED(event)) {
	wxString path = wxstr(g_settings.getString(Config::SCREENSHOT_DIRECTORY));
	if (!path.empty() && (path.Last() == '/' || path.Last() == '\\')) {
		path = path + "/";
	}

	g_gui.GetCurrentMapTab()->GetView()->GetCanvas()->TakeScreenshot(
		path, wxstr(g_settings.getString(Config::SCREENSHOT_FORMAT))
	);
}

void MainMenuBar::OnZoomIn(wxCommandEvent& event) {
	navigationMenuHandler->OnZoomIn(event);
}

void MainMenuBar::OnZoomOut(wxCommandEvent& event) {
	navigationMenuHandler->OnZoomOut(event);
}

void MainMenuBar::OnZoomNormal(wxCommandEvent& event) {
	navigationMenuHandler->OnZoomNormal(event);
}

void MainMenuBar::OnChangeViewSettings(wxCommandEvent& event) {
	viewSettingsHandler->OnChangeViewSettings(event);
}

void MainMenuBar::OnChangeFloor(wxCommandEvent& event) {
	navigationMenuHandler->OnChangeFloor(event);
}

void MainMenuBar::OnMinimapWindow(wxCommandEvent& event) {
	g_gui.CreateMinimap();
}

void MainMenuBar::OnToolOptionsWindow(wxCommandEvent& event) {
	if (g_gui.tool_options) {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.tool_options);
		if (info.IsShown()) {
			info.Hide();
		} else {
			info.Show();
		}
		g_gui.aui_manager->Update();
	}
}

void MainMenuBar::OnIngamePreviewWindow(wxCommandEvent& event) {
	if (g_preview.IsVisible()) {
		g_preview.Hide();
	} else {
		g_preview.Create();
	}
}

void MainMenuBar::OnBrushItemsWindow(wxCommandEvent& event) {
	if (g_gui.brush_items_window) {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.brush_items_window);
		if (info.IsShown()) {
			info.Hide();
		} else {
			info.Show();
			g_gui.brush_items_window->SetActiveBrush(g_gui.GetCurrentBrush());
		}
		g_gui.aui_manager->Update();
	}
}

void MainMenuBar::OnTilePropertiesWindow(wxCommandEvent& event) {
	if (g_gui.tile_properties_panel) {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.tile_properties_panel);
		if (info.IsShown()) {
			info.Hide();
		} else {
			info.Show();
		}
		g_gui.aui_manager->Update();
	}
}


void MainMenuBar::OnSearchResultsWindow(wxCommandEvent& WXUNUSED(event)) {
	g_search.ShowSearchWindow();
}

void MainMenuBar::OnNewPalette(wxCommandEvent& event) {
	paletteMenuHandler->OnNewPalette(event);
}

void MainMenuBar::OnShowPalette(wxCommandEvent& event) {
	paletteMenuHandler->OnShowPalette(event);
}

void MainMenuBar::OnSelectHousePalette(wxCommandEvent& event) {
	paletteMenuHandler->OnSelectHousePalette(event);
}

void MainMenuBar::OnSelectWaypointPalette(wxCommandEvent& event) {
	paletteMenuHandler->OnSelectWaypointPalette(event);
}

void MainMenuBar::OnScriptsOpenFolder(wxCommandEvent& event) {
	if (scriptMenuHandler) scriptMenuHandler->OnScriptsOpenFolder(event);
}

void MainMenuBar::OnScriptsReload(wxCommandEvent& event) {
	if (scriptMenuHandler) scriptMenuHandler->OnScriptsReload(event);
}

void MainMenuBar::OnScriptsManager(wxCommandEvent& event) {
	if (scriptMenuHandler) scriptMenuHandler->OnScriptsManager(event);
}


void MainMenuBar::OnStartLive(wxCommandEvent& event) {
	LiveDialogs::ShowHostDialog(frame, g_gui.GetCurrentEditor());
}

void MainMenuBar::OnJoinLive(wxCommandEvent& event) {
	LiveDialogs::ShowJoinDialog(frame);
	Update();
}

void MainMenuBar::OnCloseLive(wxCommandEvent& event) {
	Editor* editor = g_gui.GetCurrentEditor();
	if (editor && editor->live_manager.IsLive()) {
		g_gui.CloseLiveEditors(&editor->live_manager.GetSocket());
	}

	Update();
}
