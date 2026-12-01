
#include <wx/activityindicator.h>
//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/main_frame.h"
#include "ui/managers/status_manager.h"

#include "ui/dialog_util.h"
#include "app/application.h"
#include "util/file_system.h"
#include "editor/hotkey_manager.h"

#include "app/updater.h"
#include "editor/editor.h"
#include "editor/managers/editor_manager.h"
#include "game/sprites.h"
#include "palette/palette_window.h"
#include "rendering/ui/minimap_window.h"
#include "ui/about_window.h"
#include "ui/brush_items/brush_items_window.h"
#include "ui/dialogs/goto_position_dialog.h"
#include "ui/main_menubar.h"
#include "ui/map_tab.h"
#include "ui/result_window.h"
#include "ui/tile_properties/tile_properties_panel.h"
#include <wx/slider.h>
#include <wx/stattext.h>
#include "lua/lua_dialog.h"
#include "lua/lua_script_manager.h"
#include "lua/lua_scripts_window.h"

#include "game/materials.h"
#include "map/map.h"
#include "game/complexitem.h"
#include "game/creature.h"

#include <spdlog/spdlog.h>

MainFrame::MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size) :
	wxFrame((wxFrame*)nullptr, -1, title, pos, size, wxDEFAULT_FRAME_STYLE) {
	// Receive idle events
	SetExtraStyle(wxWS_EX_PROCESS_IDLE);

#if wxCHECK_VERSION(3, 1, 0) // 3.1.0 or higher
	// Make sure ShowFullScreen() uses the full screen API on macOS
	EnableFullScreenView(true);
#endif

	// Creates the file-dropdown menu
	menu_bar = std::make_unique<MainMenuBar>(this);
	std::vector<std::string> warnings;
	wxString error;

	wxFileName filename;
	filename.Assign(FileSystem::GetFoundDataDirectory() + "menubar.xml");
	if (!filename.FileExists()) {
		filename = FileName(FileSystem::GetDataDirectory() + "menubar.xml");
	}

	if (!menu_bar->Load(filename, warnings, error)) {
		wxLogError(wxString() + "Could not load menubar.xml, editor will NOT be able to show its menu.\n");
	}

	wxStatusBar* statusbar = CreateStatusBar(1, wxSTB_DEFAULT_STYLE & ~wxSTB_SIZEGRIP);
	statusbar->SetFieldsCount(5);
	// FPS | tile description (stretch) | coordinates | floor/zoom | autoborder state
	const int status_widths[5] = { FromDIP(80), -1, FromDIP(150), FromDIP(160), FromDIP(130) };
	statusbar->SetStatusWidths(5, status_widths);
	statusbar->SetStatusText(StatusManager::AutoborderStatusLabel(), 4);

	m_activity_indicator = new wxActivityIndicator(statusbar, wxID_ANY);
	m_activity_indicator->Hide();

	statusbar->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
		if (m_activity_indicator && m_activity_indicator->IsShown()) {
			wxRect r;
			if (GetStatusBar() && GetStatusBar()->GetFieldRect(3, r)) {
				m_activity_indicator->SetSize(r);
			}
		}
		event.Skip();
	});
	SetStatusText(wxString("Welcome to ") << __W_RME_APPLICATION_NAME__ << " " << __W_RME_VERSION__);

	// Le sizer
	g_gui.aui_manager = new wxAuiManager(this);
	g_gui.tabbook = new MapTabbook(this, wxID_ANY);

	tool_bar = std::make_unique<MainToolBar>(this, g_gui.aui_manager);

	g_gui.aui_manager->AddPane(g_gui.tabbook, wxAuiPaneInfo().CenterPane().Floatable(false).CloseButton(false).PaneBorder(false));

	g_gui.tile_properties_panel = new TilePropertiesPanel(this);
	g_gui.aui_manager->AddPane(g_gui.tile_properties_panel,
		wxAuiPaneInfo()
			.Name("TileProperties")
			.Caption("Tile Properties")
			.Right()
			.Layer(1)
			.Position(2)
			.CloseButton(true)
			.MaximizeButton(true)
			.BestSize(358, 500)
			.MinSize(g_gui.tile_properties_panel->GetMinSize())
	);
	// The panel gets this after wxWidgets rescaled its minimum, docked or floating.
	// The AUI pane keeps the old pixels and would push them back onto the panel at the next layout.
	g_gui.tile_properties_panel->Bind(wxEVT_DPI_CHANGED, [](wxDPIChangedEvent& event) {
		event.Skip();
		if (!g_gui.aui_manager) {
			return;
		}
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.tile_properties_panel);
		if (info.IsOk()) {
			info.MinSize(g_gui.tile_properties_panel->GetMinSize());
		}
	});
	g_gui.brush_items_window = new BrushItemsWindow(this);
	g_gui.aui_manager->AddPane(g_gui.brush_items_window,
		wxAuiPaneInfo()
			.Name("BrushItems")
			.Caption("Brush Items")
			.Left()
			.Layer(0)
			.Position(2)
			.CloseButton(true)
			.MaximizeButton(true)
			.Floatable(true)
			.BestSize(220, 250)
			.MinSize(FromDIP(wxSize(220, 180)))
	);

	// Create Script Manager panel (dockable)
	LuaScriptsWindow* scriptsWindow = new LuaScriptsWindow(this);
	LuaScriptsWindow::SetInstance(scriptsWindow);
	g_gui.aui_manager->AddPane(scriptsWindow,
		wxAuiPaneInfo()
			.Name("ScriptManager")
			.Caption("Script Manager")
			.Right()
			.CloseButton(true)
			.MaximizeButton(false)
			.MinimizeButton(false)
			.Floatable(true)
			.BestSize(450, 350)
			.MinSize(FromDIP(wxSize(300, 200)))
			.Hide()  // Hidden by default, show from menu
	);

	g_gui.aui_manager->Update();

	UpdateMenubar();

	Bind(wxEVT_CLOSE_WINDOW, &MainFrame::OnExit, this);
	Bind(wxEVT_AUI_PANE_CLOSE, [this](wxAuiManagerEvent& event) {
		wxAuiPaneInfo* pane = event.GetPane();
		if (!pane) {
			event.Skip();
			return;
		}
		if (pane->name == StandardToolBar::PANE_NAME) {
			g_settings.setInteger(Config::SHOW_TOOLBAR_STANDARD, 0);
			if (menu_bar) {
				menu_bar->CheckItem(MenuBar::VIEW_TOOLBARS_STANDARD, false);
			}
		} else if (pane->name == BrushToolBar::PANE_NAME) {
			g_settings.setInteger(Config::SHOW_TOOLBAR_BRUSHES, 0);
			if (menu_bar) {
				menu_bar->CheckItem(MenuBar::VIEW_TOOLBARS_BRUSHES, false);
			}
		} else if (pane->name == PositionToolBar::PANE_NAME) {
			g_settings.setInteger(Config::SHOW_TOOLBAR_POSITION, 0);
			if (menu_bar) {
				menu_bar->CheckItem(MenuBar::VIEW_TOOLBARS_POSITION, false);
			}
		} else if (pane->name == SizeToolBar::PANE_NAME) {
			g_settings.setInteger(Config::SHOW_TOOLBAR_SIZES, 0);
			if (menu_bar) {
				menu_bar->CheckItem(MenuBar::VIEW_TOOLBARS_SIZES, false);
			}
		} else if (pane->name == LightToolBar::PANE_NAME) {
			g_settings.setInteger(Config::SHOW_TOOLBAR_LIGHT, 0);
			if (menu_bar) {
				menu_bar->CheckItem(MenuBar::VIEW_TOOLBARS_LIGHT, false);
			}
		}
		event.Skip();
	});

#ifdef _USE_UPDATER_
#endif
	Bind(EVT_UPDATE_MENUS, &MainFrame::OnUpdateMenus, this);
	Bind(wxEVT_IDLE, &MainFrame::OnIdle, this);
	Bind(wxEVT_DPI_CHANGED, [this](wxDPIChangedEvent& event) {
		spdlog::info("MainFrame: DPI changed from ({}, {}) to ({}, {})",
			event.GetOldDPI().x, event.GetOldDPI().y,
			event.GetNewDPI().x, event.GetNewDPI().y);
		if (g_gui.aui_manager) {
			g_gui.aui_manager->Update();
		}
		g_gui.RefreshView(true);
		event.Skip();
	});
}

MainFrame::~MainFrame() {
	menu_bar.reset();
	tool_bar.reset();
}

void MainFrame::OnIdle(wxIdleEvent& event) {
	// Re-evaluating the whole menu bar and toolbar is expensive (every item/button
	// goes through wx update-UI dispatch and GDI). Doing it on every idle together
	// with event.RequestMore() turned the idle loop into a full-CPU spin that
	// starved the render timer: the profiler showed the main thread almost entirely
	// in menu/toolbar/GDI work, never in the map render. Update at most a few times
	// per second and do not request an immediate re-entry; idle events still fire
	// whenever the message queue drains, so the UI stays current.
	const auto now = std::chrono::steady_clock::now();
	if (last_ui_update_ == std::chrono::steady_clock::time_point{} || now - last_ui_update_ >= std::chrono::milliseconds(100)) {
		last_ui_update_ = now;
		if (menu_bar) {
			menu_bar->Update();
		}
		if (tool_bar) {
			tool_bar->UpdateButtons();
		}
	}
	event.Skip();
}

#ifdef _USE_UPDATER_
void MainFrame::OnUpdateDataReceived(const std::string& data) {
	size_t first_colon = data.find(':');
	size_t second_colon = data.find(':', first_colon + 1);

	if (first_colon == std::string::npos || second_colon == std::string::npos) {
		return;
	}

	std::string update = data.substr(0, first_colon);
	std::string verstr = data.substr(first_colon + 1, second_colon - first_colon - 1);
	std::string url = (second_colon == data.size() ? "" : data.substr(second_colon + 1));

	if (update == "yes") {
		int ret = DialogUtil::PopupDialog(
			"Update Notice",
			wxString("There is a new update available (") << wxstr(verstr) << "). Do you want to go to the website and download it?",
			wxYES | wxNO,
			"I don't want any update notices",
			Config::AUTOCHECK_FOR_UPDATES
		);
		if (ret == wxID_YES) {
			::wxLaunchDefaultBrowser(wxstr(url), wxBROWSER_NEW_WINDOW);
		}
	}
}
#endif

void MainFrame::OnUpdateMenus(wxCommandEvent&) {
	UpdateMenubar();
	g_gui.UpdateMinimap(true);
	g_gui.UpdateTitle();
}

#ifdef __WINDOWS__
bool MainFrame::MSWTranslateMessage(WXMSG* msg) {
	if (g_hotkeys.AreHotkeysEnabled()) {
		if (wxFrame::MSWTranslateMessage(msg)) {
			return true;
		}
	} else {
		if (wxWindow::MSWTranslateMessage(msg)) {
			return true;
		}
	}
	return false;
}
#endif

void MainFrame::UpdateMenubar() {
	menu_bar->RefreshScriptsMenu();
	menu_bar->Update();
	tool_bar->UpdateButtons();
}

bool MainFrame::DoQueryClose() {
	Editor* editor = g_gui.GetCurrentEditor();
	if (editor) {
		if (editor->live_manager.IsLive()) {
			long ret = DialogUtil::PopupDialog(
				"Must Close Server",
				wxString("You are currently connected to a live server, to close this map the connection must be severed."),
				wxOK | wxCANCEL
			);
			if (ret == wxID_OK) {
				editor->live_manager.CloseServer();
			} else {
				return false;
			}
		}
	}
	return true;
}

bool MainFrame::DoQuerySaveTileset(bool doclose) {
	return true;
}

bool MainFrame::DoQuerySave(bool doclose) {
	if (!g_gui.IsEditorOpen()) {
		return true;
	}

    Editor* editor = g_gui.GetCurrentEditor();
    if (!editor) {
        return true;
    }
    return DoQuerySave(*editor, g_editors.GetCurrentMapTab(), doclose);
}

bool MainFrame::DoQuerySave(Editor& editor, MapTab* map_tab, bool doclose)
{
    if (!DoQuerySaveTileset()) {
		return false;
	}

    if (editor.live_manager.IsClient()) {
		long ret = DialogUtil::PopupDialog(
			"Disconnect",
			"Do you want to disconnect?",
			wxYES | wxNO
		);

		if (ret != wxID_YES) {
			return false;
		}

		editor.live_manager.CloseServer();
        return DoQuerySave(editor, map_tab, doclose);
    } else if (editor.live_manager.IsServer()) {
		long ret = DialogUtil::PopupDialog(
			"Shutdown",
			"Do you want to shut down the server? (any clients will be disconnected)",
			wxYES | wxNO
		);

		if (ret != wxID_YES) {
			return false;
		}

		editor.live_manager.CloseServer();
        return DoQuerySave(editor, map_tab, doclose);
    } else if (g_editors.ShouldSave(editor)) {
        long ret = DialogUtil::PopupDialog(
            "Save changes", "Do you want to save your changes to \"" + wxstr(editor.map.getName()) + "\"?", wxYES | wxNO | wxCANCEL
        );

        if (ret == wxID_YES) {
            if (editor.map.hasFile()) {
                if (!g_editors.SaveMap(editor, map_tab, FileName(""), true)) {
                    // The save failed or was cancelled: keep the map open
					// instead of closing it and losing the changes.
					return false;
                }
            } else {
                wxFileDialog file(this, "Save...", "", "", "*.otbm", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
				int32_t result = file.ShowModal();
				if (result != wxID_OK) {
					return false;
				}
                if (!g_editors.SaveMap(editor, map_tab, file.GetPath(), true)) {
                    return false;
                }
            }
        } else if (ret == wxID_CANCEL) {
			return false;
		}
    }

    if (doclose) {
		UnnamedRenderingLock();
        if (map_tab && g_gui.tabbook) {
            const int tab_idx = g_gui.tabbook->GetTabIndex(map_tab->GetWindow());
            if (tab_idx != wxNOT_FOUND) {
                g_editors.CloseTab(tab_idx);
            }
        } else {
            g_gui.CloseCurrentEditor();
        }
    }

	return true;
}

bool MainFrame::DoQueryImportCreatures() {
	if (g_creatures.hasMissing()) {
		long ret = DialogUtil::PopupDialog("Missing creatures", "There are missing creatures and/or NPC in the editor, do you want to load them from an OT monster/npc file?", wxYES | wxNO);
		if (ret == wxID_YES) {
			do {
				wxFileDialog dlg(g_gui.root, "Import monster/npc file", "", "", "*.xml", wxFD_OPEN | wxFD_MULTIPLE | wxFD_FILE_MUST_EXIST);
				if (dlg.ShowModal() == wxID_OK) {
					wxArrayString paths;
					dlg.GetPaths(paths);
					for (uint32_t i = 0; i < paths.GetCount(); ++i) {
						wxString error;
						std::vector<std::string> warnings;
						bool ok = g_creatures.importXMLFromOT(FileName(paths[i]), error, warnings);
						if (ok) {
							DialogUtil::LoadWarningsDialog(g_gui.root, "Monster loader errors", warnings);
						} else {
							DialogUtil::PopupDialog(g_gui.root, "Error", "Error OT data file \"" + paths[i] + "\".\n" + error, wxOK | wxICON_INFORMATION);
						}
					}
				} else {
					break;
				}
			} while (g_creatures.hasMissing());
		}
	}
	g_gui.RefreshPalettes();
	return true;
}

void MainFrame::UpdateFloorMenu() {
	menu_bar->UpdateFloorMenu();
}

bool MainFrame::LoadMap(FileName name) {
	return g_gui.LoadMap(name);
}

void MainFrame::OnExit(wxCloseEvent& event) {
	// clicking 'x' button
	// do you want to save map changes?
	while (g_gui.IsEditorOpen()) {
		if (!DoQuerySave()) {
			if (event.CanVeto()) {
				event.Veto();
				return;
			} else {
				break;
			}
		}
	}
	g_layout.SavePerspective();

	// Nothing here can be cancelled or measured, but the editor must not look
	// dead (nor be dragged around) while it frees the maps, the GL resources and
	// the version data. The dialog is destroyed inside this scope, before the
	// frame itself, and each step updates its message.
	{
		ScopedInfoBar closing("Closing editor...");

		g_palettes.DestroyPalettes();

		closing.SetText("Closing windows...");
		g_minimap.Destroy();
		g_search.DestroySearchWindow();
		LuaDialog::DestroyDockPanelsForShutdown();

		closing.SetText("Closing docked panels...");
		if (g_gui.aui_manager) {
			g_gui.aui_manager->UnInit();
			delete g_gui.aui_manager;
			g_gui.aui_manager = nullptr;
		}

		closing.SetText("Saving settings...");
		static_cast<Application&>(wxGetApp()).Unload();
	}

	Destroy();
}

void MainFrame::AddRecentFile(const FileName& file) {
	menu_bar->recentFilesManager.AddFile(file);
}

bool MainFrame::RemoveRecentFile(const wxString& path)
{
    return menu_bar->recentFilesManager.RemoveFile(path);
}

std::size_t MainFrame::ClearMissingRecentFiles()
{
    return menu_bar->recentFilesManager.ClearMissingFiles();
}

void MainFrame::LoadRecentFiles() {
	menu_bar->recentFilesManager.Load();
}

void MainFrame::SaveRecentFiles() {
	menu_bar->recentFilesManager.Save();
}

std::vector<wxString> MainFrame::GetRecentFiles() {
	return menu_bar->recentFilesManager.GetFiles();
}

void MainFrame::PrepareDC(wxDC& dc) {
	dc.SetLogicalOrigin(0, 0);
	dc.SetAxisOrientation(1, 0);
	dc.SetUserScale(1.0, 1.0);
	dc.SetMapMode(wxMM_TEXT);
}



void MainFrame::StartBusyAnimation() {
	if (m_activity_indicator && GetStatusBar()) {
		wxRect r;
		GetStatusBar()->GetFieldRect(3, r);
		m_activity_indicator->SetSize(r);
		m_activity_indicator->Show();
		m_activity_indicator->Start();
	}
}

void MainFrame::StopBusyAnimation() {
	if (m_activity_indicator) {
		m_activity_indicator->Stop();
		m_activity_indicator->Hide();
	}
}
