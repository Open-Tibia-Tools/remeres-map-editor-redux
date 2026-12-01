//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/managers/layout_manager.h"
#include "app/managers/version_manager.h"
#include "ui/gui.h"
#include "app/application.h"
#include "palette/palette_window.h"
#include "palette/house/house_palette.h"
#include "palette/managers/palette_manager.h"
#include "ui/managers/palette_layout_plan.h"

#include "rendering/ui/minimap_window.h"
#include "ui/main_menubar.h"
#include "ui/main_toolbar.h"
#include <wx/display.h>
#include "ui/managers/minimap_manager.h"
#include "ingame_preview/ingame_preview_manager.h"
#include "ingame_preview/ingame_preview_window.h"
#include "ui/managers/status_manager.h"
#include "ui/tool_options_window.h"
#include "ui/brush_items/brush_items_window.h"
#include "ui/tile_properties/tile_properties_panel.h"
#include "lua/lua_scripts_window.h"

LayoutManager g_layout;

namespace {
	// Dragging a sidebar's edge resizes the wxAUI dock, not the pane, and
	// SavePaneInfo() only writes the pane, so the width was lost on restart.
	// wxAUI sizes a new dock from its panes' best sizes, so record each docked
	// pane's current size as its best size before saving it.
	wxString SavePaneInfoWithCurrentSize(wxAuiManager& manager, wxWindow* window) {
		wxAuiPaneInfo& info = manager.GetPane(window);
		if (info.IsOk() && info.IsDocked() && info.IsShown() && !info.IsMaximized()) {
			const wxSize size = window->GetSize();
			if (size.x > 0 && size.y > 0) {
				info.BestSize(size);
			}
		}
		return manager.SavePaneInfo(info);
	}

	// Every palette is hidden: it is saved shown, at the size it had while it was last shown (recorded
	// by the palette's size events, never read from the hidden window), so the next start has a
	// palette at the last width. The pane itself stays hidden in this session.
	wxString SaveHiddenPaneInfoShown(wxAuiManager& manager, PaletteWindow* palette) {
		wxAuiPaneInfo info = manager.GetPane(palette);
		if (info.IsOk()) {
			if (const std::optional<PaneSize> size = HiddenPaneSaveSize(palette->GetLastShownSize(), info.IsDocked(), info.IsMaximized())) {
				info.BestSize(size->width, size->height);
			}
		}
		info.Show(true);
		return manager.SavePaneInfo(info);
	}

	[[nodiscard]] bool PaneNameTakenByOther(wxAuiManager& manager, const wxString& name, const wxWindow* window) {
		const wxAuiPaneInfoArray& panes = manager.GetAllPanes();
		for (size_t index = 0; index < panes.GetCount(); ++index) {
			if (panes.Item(index).name == name && panes.Item(index).window != window) {
				return true;
			}
		}
		return false;
	}

} // namespace

void LayoutManager::ApplySavedPaneInfo(wxAuiPaneInfo& info, const wxWindow* window, const wxString& saved_info) {
	const wxString current_name = info.name;
	wxAuiPaneInfo saved;
	g_gui.aui_manager->LoadPaneInfo(saved_info, saved);
	const bool saved_name_taken = PaneNameTakenByOther(*g_gui.aui_manager, saved.name, window);
	g_gui.aui_manager->LoadPaneInfo(saved_info, info);
	info.Name(wxstr(ResolveRestoredPaneName(nstr(saved.name), nstr(current_name), saved_name_taken)));
}

void LayoutManager::EnsurePaneOnScreen(wxAuiPaneInfo& info) {
	if (info.IsFloatable()) {
		bool offscreen = true;
		for (uint32_t index = 0; index < wxDisplay::GetCount(); ++index) {
			wxDisplay display(index);
			wxRect rect = display.GetClientArea();
			if (rect.Contains(info.floating_pos)) {
				offscreen = false;
				break;
			}
		}

		if (offscreen) {
			info.Dock();
		}
	}
}

void LayoutManager::UpdatePaletteActivePage(PaletteWindow* palette, const std::string& page_name) {
	if (g_layout.IsLoadingPerspective() || !palette || !g_gui.aui_manager || page_name.empty()) {
		return;
	}
	const wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(palette);
	if (!info.IsOk() || info.name.empty()) {
		return;
	}

	const std::string pane_name = nstr(info.name);
	std::string current_data = g_settings.getString(Config::PALETTE_ACTIVE_PAGE);
	std::unordered_map<std::string, std::string> pane_pages;

	if (!current_data.empty()) {
		if (current_data.find('=') != std::string::npos) {
			std::stringstream ss(current_data);
			std::string item;
			while (std::getline(ss, item, '|')) {
				auto eq = item.find('=');
				if (eq != std::string::npos) {
					pane_pages[item.substr(0, eq)] = item.substr(eq + 1);
				}
			}
		} else {
			pane_pages[pane_name] = current_data;
		}
	}

	pane_pages[pane_name] = page_name;

	std::string serialized;
	for (const auto& [pname, ppage] : pane_pages) {
		serialized += pname + "=" + ppage + "|";
	}
	g_settings.setString(Config::PALETTE_ACTIVE_PAGE, serialized);
}

LayoutManager::LayoutManager() {
}

LayoutManager::~LayoutManager() {
}

void LayoutManager::LoadPerspective() {
	struct PerspectiveGuard {
		bool& flag;
		explicit PerspectiveGuard(bool& f) : flag(f) { flag = true; }
		~PerspectiveGuard() { flag = false; }
	} guard(m_isLoadingPerspective);

	if (!g_version.IsVersionLoaded()) {
		if (g_settings.getInteger(Config::WINDOW_MAXIMIZED)) {
			g_gui.root->Maximize();
		} else {
			g_gui.root->SetSize(wxSize(
				g_settings.getInteger(Config::WINDOW_WIDTH),
				g_settings.getInteger(Config::WINDOW_HEIGHT)
			));
		}
	} else {
		const std::vector<std::string> palette_list = SplitPaletteLayout(g_settings.getString(Config::PALETTE_LAYOUT));

		if (palette_list.empty() && g_palettes.palettes.empty()) {
			g_gui.CreatePalette();
		}

		// Restoring the perspective runs twice on a normal start (application init and, later,
		// when the client version is loaded), so the palettes already registered are reused,
		// matched to the saved panes by pane name (see PlanPaletteRestore).
		std::vector<std::string> saved_names;
		saved_names.reserve(palette_list.size());
		for (const std::string& entry : palette_list) {
			wxAuiPaneInfo saved;
			g_gui.aui_manager->LoadPaneInfo(wxstr(entry), saved);
			saved_names.push_back(nstr(saved.name));
		}
		// Only palettes with a registered pane can take saved info; the others would drop it.
		std::vector<PaletteWindow*> existing;
		std::vector<std::string> existing_names;
		for (PaletteWindow* palette : g_palettes.palettes) {
			if (!palette) {
				continue;
			}
			if (const wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(palette); info.IsOk()) {
				existing.push_back(palette);
				existing_names.push_back(nstr(info.name));
			}
		}

		for (const PaletteRestoreStep& step : PlanPaletteRestore(saved_names, existing_names)) {
			const wxString saved_info = wxstr(palette_list[step.saved_index]);
			PaletteWindow* palette = nullptr;
			if (step.existing_palette) {
				palette = existing[*step.existing_palette];
				ApplySavedPaneInfo(g_gui.aui_manager->GetPane(palette), palette, saved_info);
			} else {
				// The saved size goes in before the pane is first laid out: wxAUI sizes a new
				// dock from its panes' best sizes once and keeps that width afterwards.
				palette = g_gui.CreatePalette(saved_info);
			}
			if (!palette) {
				continue;
			}

			wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(palette);
			if (info.IsOk()) {
				EnsurePaneOnScreen(info);
			}
		}

		if (g_settings.getInteger(Config::MINIMAP_VISIBLE)) {
			if (!g_minimap.GetWindow()) {
				wxAuiPaneInfo info = MinimapManager::DefaultPaneInfo();

				const wxString& data = wxstr(g_settings.getString(Config::MINIMAP_LAYOUT));
				if (!data.empty()) {
					g_gui.aui_manager->LoadPaneInfo(data, info);
				}
				MinimapManager::NormalizePaneInfo(info);

				g_minimap.SetWindow(new MinimapWindow(g_gui.root));
				g_gui.aui_manager->AddPane(g_minimap.GetWindow(), info);
			} else {
				wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_minimap.GetWindow());

				const wxString& data = wxstr(g_settings.getString(Config::MINIMAP_LAYOUT));
				if (!data.empty()) {
					g_gui.aui_manager->LoadPaneInfo(data, info);
				}
				MinimapManager::NormalizePaneInfo(info);
			}

			wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_minimap.GetWindow());
			EnsurePaneOnScreen(info);
		}
		g_status.UpdateTitle();
		g_gui.root->UpdateMenubar();
	}

	if (g_settings.getInteger(Config::INGAME_PREVIEW_VISIBLE)) {
		g_preview.Create(false);
		if (g_preview.GetWindow()) {
			wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_preview.GetWindow());
			EnsurePaneOnScreen(info);
		}
	}

	// Initialize ToolOptionsWindow
	if (!g_gui.tool_options) {
		g_gui.tool_options = new ToolOptionsWindow(g_gui.root);

		wxAuiPaneInfo info;
		wxString layout = wxstr(g_settings.getString(Config::TOOL_OPTIONS_LAYOUT));
		if (!layout.empty()) {
			g_gui.aui_manager->LoadPaneInfo(layout, info);
		} else {
			info.Name("ToolOptions").Caption("Brush Options").Left().Layer(0).Position(0).CloseButton(true).MaximizeButton(true).BestSize(220, 330);
		}
		if (info.name.empty()) {
			info.Name("ToolOptions");
		}
		info.MinSize(g_gui.root ? g_gui.root->FromDIP(wxSize(220, 180)) : wxSize(220, 180));

		g_gui.aui_manager->AddPane(g_gui.tool_options, info);
	} else {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.tool_options);
		wxString layout = wxstr(g_settings.getString(Config::TOOL_OPTIONS_LAYOUT));
		if (!layout.empty()) {
			g_gui.aui_manager->LoadPaneInfo(layout, info);
		}
		info.MinSize(g_gui.root ? g_gui.root->FromDIP(wxSize(220, 180)) : wxSize(220, 180));
	}

	if (g_gui.tool_options) {
		g_gui.tool_options->ReloadSettings();
		if (PaletteWindow* palette = g_gui.GetPalette()) {
			g_gui.ActivatePalette(palette);
		}
	}

	const std::string active_page_data = g_settings.getString(Config::PALETTE_ACTIVE_PAGE);
	if (!active_page_data.empty()) {
		if (active_page_data.find('=') != std::string::npos) {
			std::unordered_map<std::string, std::string> pane_pages;
			std::stringstream ss(active_page_data);
			std::string item;
			while (std::getline(ss, item, '|')) {
				auto eq = item.find('=');
				if (eq != std::string::npos) {
					pane_pages[item.substr(0, eq)] = item.substr(eq + 1);
				}
			}
			const std::vector<PaletteWindow*> palettes_copy(g_palettes.palettes.begin(), g_palettes.palettes.end());
			for (auto* palette : palettes_copy) {
				if (!palette || !g_gui.aui_manager) {
					continue;
				}
				const wxAuiPaneInfo& pinfo = g_gui.aui_manager->GetPane(palette);
				if (!pinfo.IsOk()) {
					continue;
				}
				auto it = pane_pages.find(nstr(pinfo.name));
				if (it != pane_pages.end()) {
					palette->SelectPage(it->second);
				}
			}
		} else {
			if (PaletteWindow* palette = g_gui.GetPalette()) {
				palette->SelectPage(active_page_data);
			}
		}
	}

	if (g_gui.tile_properties_panel) {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.tile_properties_panel);
		if (info.IsOk()) {
			const wxString layout = wxstr(g_settings.getString(Config::TILE_PROPERTIES_LAYOUT));
			if (!layout.empty()) {
				g_gui.aui_manager->LoadPaneInfo(layout, info);
				EnsurePaneOnScreen(info);
			}
		}
	}

	if (g_gui.brush_items_window) {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(g_gui.brush_items_window);
		if (info.IsOk()) {
			const wxString layout = wxstr(g_settings.getString(Config::BRUSH_ITEMS_LAYOUT));
			if (!layout.empty()) {
				g_gui.aui_manager->LoadPaneInfo(layout, info);
				EnsurePaneOnScreen(info);
			}
			if (info.IsShown()) {
				g_gui.brush_items_window->SetActiveBrush(g_gui.GetCurrentBrush());
			}
		}
	}

	if (LuaScriptsWindow* scripts = LuaScriptsWindow::Get()) {
		wxAuiPaneInfo& info = g_gui.aui_manager->GetPane(scripts);
		if (info.IsOk()) {
			const wxString layout = wxstr(g_settings.getString(Config::SCRIPTS_MANAGER_LAYOUT));
			if (!layout.empty()) {
				g_gui.aui_manager->LoadPaneInfo(layout, info);
				EnsurePaneOnScreen(info);
			}
		}
	}


	g_gui.aui_manager->Update();
	if (g_gui.root && g_gui.root->GetAuiToolBar()) {
		g_gui.root->GetAuiToolBar()->LoadPerspective();
	}
}

void LayoutManager::SavePerspective() {
	g_settings.setInteger(Config::WINDOW_MAXIMIZED, g_gui.root->IsMaximized());
	g_settings.setInteger(Config::WINDOW_WIDTH, g_gui.root->GetSize().GetWidth());
	g_settings.setInteger(Config::WINDOW_HEIGHT, g_gui.root->GetSize().GetHeight());

	g_settings.setInteger(Config::MINIMAP_VISIBLE, g_minimap.GetWindow() ? 1 : 0);

	const std::vector<PaletteWindow*> palettes_copy(g_palettes.palettes.begin(), g_palettes.palettes.end());
	std::vector<PaneVisibility> visibility;
	visibility.reserve(palettes_copy.size());
	for (PaletteWindow* palette : palettes_copy) {
		const bool shown = palette && g_gui.aui_manager && g_gui.aui_manager->GetPane(palette).IsShown();
		visibility.push_back(shown ? PaneVisibility::Shown : PaneVisibility::Hidden);
	}
	// Without palettes (closed before a client was loaded) the saved layout is kept.
	if (const std::optional<PaletteLayoutSavePlan> plan = PlanPaletteLayoutSave(visibility)) {
		wxString pinfo;
		wxString palette_pages_info;
		for (const std::size_t index : plan->palettes) {
			PaletteWindow* palette = palettes_copy[index];
			if (!palette || !g_gui.aui_manager) {
				continue;
			}
			pinfo << (plan->show_hidden ? SaveHiddenPaneInfoShown(*g_gui.aui_manager, palette) : SavePaneInfoWithCurrentSize(*g_gui.aui_manager, palette)) << "|";
			const wxAuiPaneInfo& p_info = g_gui.aui_manager->GetPane(palette);
			const std::string page_name = palette->GetSelectedPageName();
			if (!page_name.empty() && !p_info.name.empty()) {
				palette_pages_info << p_info.name << "=" << wxstr(page_name) << "|";
			}
		}
		if (!pinfo.empty()) {
			g_settings.setString(Config::PALETTE_LAYOUT, nstr(pinfo));
		}
		if (!palette_pages_info.empty()) {
			g_settings.setString(Config::PALETTE_ACTIVE_PAGE, nstr(palette_pages_info));
		}
	}

	if (g_minimap.GetWindow()) {
		wxString s = SavePaneInfoWithCurrentSize(*g_gui.aui_manager, g_minimap.GetWindow());
		g_settings.setString(Config::MINIMAP_LAYOUT, nstr(s));
	}

	if (g_gui.tool_options) {
		wxString s = SavePaneInfoWithCurrentSize(*g_gui.aui_manager, g_gui.tool_options);
		g_settings.setString(Config::TOOL_OPTIONS_LAYOUT, nstr(s));
	}

	if (g_gui.tile_properties_panel) {
		wxString s = SavePaneInfoWithCurrentSize(*g_gui.aui_manager, g_gui.tile_properties_panel);
		g_settings.setString(Config::TILE_PROPERTIES_LAYOUT, nstr(s));
	}

	if (g_gui.brush_items_window) {
		wxString s = SavePaneInfoWithCurrentSize(*g_gui.aui_manager, g_gui.brush_items_window);
		g_settings.setString(Config::BRUSH_ITEMS_LAYOUT, nstr(s));
	}

	if (LuaScriptsWindow* scripts = LuaScriptsWindow::Get()) {
		wxString s = SavePaneInfoWithCurrentSize(*g_gui.aui_manager, scripts);
		g_settings.setString(Config::SCRIPTS_MANAGER_LAYOUT, nstr(s));
	}

	g_settings.setInteger(Config::INGAME_PREVIEW_VISIBLE, g_preview.IsVisible() ? 1 : 0);
	if (g_preview.GetWindow()) {
		wxString s = SavePaneInfoWithCurrentSize(*g_gui.aui_manager, g_preview.GetWindow());
		g_settings.setString(Config::INGAME_PREVIEW_LAYOUT, nstr(s));
	}

	if (g_gui.root && g_gui.root->GetAuiToolBar()) {
		g_gui.root->GetAuiToolBar()->SavePerspective();
	}
}
