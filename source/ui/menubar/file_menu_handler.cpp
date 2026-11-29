#include "ui/menubar/file_menu_handler.h"
#include "app/application.h"
#include "app/main.h"
#include "ui/gui.h"
#include "ui/map/export_minimap_window.h"
#include "ui/dialogs/missing_items_dialog.h"
#include "ui/dialogs/brush_creator/brush_creator_window.h"

#include "app/managers/version_manager.h"
#include "game/creatures.h"
#include "ui/about_window.h"
#include "ui/brush_items/brush_items_window.h"
#include "ui/controls/sortable_list_box.h"
#include "ui/dat_debug_view.h"
#include "ui/dialog_util.h"
#include "ui/dialogs/client_config/client_config_dialog.h"
#include "ui/dialogs/preferences/preferences_dialog.h"
#include "ui/extension_window.h"
#include "ui/map/import_map_window.h"

FileMenuHandler::FileMenuHandler(MainFrame* frame, MainMenuBar* menubar) :
	frame(frame), menubar(menubar) {
}

FileMenuHandler::~FileMenuHandler() {
	if (preferences_dialog_) {
		preferences_dialog_->Destroy();
	}
    if (client_config_dialog_) {
        client_config_dialog_->Destroy();
    }
}

void FileMenuHandler::OnNew(wxCommandEvent& WXUNUSED(event)) {
	g_gui.NewMap();
}

void FileMenuHandler::OnOpen(wxCommandEvent& WXUNUSED(event)) {
	g_gui.OpenMap();
}

void FileMenuHandler::OnSave(wxCommandEvent& WXUNUSED(event)) {
	g_gui.SaveMap();
}

void FileMenuHandler::OnSaveAs(wxCommandEvent& WXUNUSED(event)) {
	g_gui.SaveMapAs();
}

void FileMenuHandler::OnSaveAsGzip(wxCommandEvent& WXUNUSED(event)) {
	g_gui.SaveMapAsGzip();
}

void FileMenuHandler::OnClose(wxCommandEvent& WXUNUSED(event)) {
	frame->DoQuerySave(true); // It closes the editor too
}

void FileMenuHandler::OnQuit(wxCommandEvent& WXUNUSED(event)) {
	g_gui.root->Close();
}

void FileMenuHandler::OnGenerateMap(wxCommandEvent& WXUNUSED(event)) {
	// Not implemented in original code
}

void FileMenuHandler::OnImportMap(wxCommandEvent& WXUNUSED(event)) {
	ASSERT(g_gui.GetCurrentEditor());
	wxDialog* importmap = new ImportMapWindow(frame, *g_gui.GetCurrentEditor());
	importmap->ShowModal();
	importmap->Destroy();
}

void FileMenuHandler::OnImportMonsterData(wxCommandEvent& WXUNUSED(event)) {
	wxFileDialog dlg(g_gui.root, "Import monster/npc file", "", "", "*.xml", wxFD_OPEN | wxFD_MULTIPLE | wxFD_FILE_MUST_EXIST);
	if (dlg.ShowModal() == wxID_OK) {
		wxArrayString paths;
		dlg.GetPaths(paths);
		for (uint32_t i = 0; i < paths.GetCount(); ++i) {
			wxString error;
			std::vector<std::string> warnings;
			bool ok = g_creatures.importXMLFromOT(FileName(paths[i]), error, warnings);
			if (ok) {
				DialogUtil::LoadWarningsDialog(frame, "Monster loader errors", warnings);
			} else {
				DialogUtil::PopupDialog(g_gui.root, "Error", "Error OT data file \"" + paths[i] + "\".\n" + error, wxOK | wxICON_INFORMATION);
			}
		}
	}
}

void FileMenuHandler::OnImportMinimap(wxCommandEvent& WXUNUSED(event)) {
	ASSERT(g_gui.IsEditorOpen());
}

void FileMenuHandler::OnExportMinimap(wxCommandEvent& WXUNUSED(event)) {
	if (g_gui.GetCurrentEditor()) {
		ExportMinimapWindow dlg(frame, *g_gui.GetCurrentEditor());
		dlg.ShowModal();
		dlg.Destroy();
	}
}

void FileMenuHandler::OnReloadDataFiles(wxCommandEvent& WXUNUSED(event)) {
	if (g_gui.brush_items_window) {
		g_gui.brush_items_window->SetActiveBrush(nullptr);
	}
	wxString error;
	std::vector<std::string> warnings;
	g_version.LoadVersion(g_version.GetCurrentVersionID(), error, warnings, true);
	DialogUtil::PopupDialog("Error", error, wxOK);
	DialogUtil::LoadWarningsDialog(frame, "Warnings", warnings);
}

void FileMenuHandler::OnMissingItemsReport(wxCommandEvent& WXUNUSED(event)) {
	const auto& missing = g_version.getLastMissingItems();
	if (missing.missing_in_dat.empty() && missing.missing_in_otb.empty() && missing.xml_no_otb.empty() && missing.otb_no_xml.empty()) {
		DialogUtil::PopupDialog(g_gui.root, "Missing Items Report",
		             "No missing item definitions were detected for the current client version.", wxOK | wxICON_INFORMATION);
		return;
	}
	MissingItemsDialog::Show(g_gui.root, missing, g_version.lastLoadHasOtb());
}

void FileMenuHandler::OnBrushCreator(wxCommandEvent& WXUNUSED(event)) {
	auto* window = new BrushCreatorWindow(g_gui.root);
	window->ShowModal();
	window->Destroy();
}

void FileMenuHandler::OnPreferences(wxCommandEvent& WXUNUSED(event))
{
    if (preferences_dialog_) {
		preferences_dialog_->Raise();
		preferences_dialog_->SetFocus();
		return;
	}
    preferences_dialog_ = new rme::ui::dialogs::PreferencesDialog(frame);
    preferences_dialog_->Show();
}

void FileMenuHandler::OnClientConfig(wxCommandEvent& WXUNUSED(event))
{
    if (client_config_dialog_) {
        client_config_dialog_->Raise();
        client_config_dialog_->SetFocus();
        return;
    }
    client_config_dialog_ = new rme::ui::dialogs::ClientConfigDialog(frame);
    client_config_dialog_->Show();
}

void FileMenuHandler::OnListExtensions(wxCommandEvent& WXUNUSED(event)) {
	ExtensionsDialog exts(frame);
	exts.ShowModal();
}

void FileMenuHandler::OnGotoWebsite(wxCommandEvent& WXUNUSED(event)) {
	::wxLaunchDefaultBrowser(__SITE_URL__, wxBROWSER_NEW_WINDOW);
}

void FileMenuHandler::OnAbout(wxCommandEvent& WXUNUSED(event)) {
	AboutWindow about(frame);
	about.ShowModal();
}
