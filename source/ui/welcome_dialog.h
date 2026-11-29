#ifndef WELCOME_DIALOG_H
#define WELCOME_DIALOG_H

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <wx/wx.h>

#include "io/iomap_otbm.h"
#include "ui/welcome/startup_map_presentation.h"
#include "ui/welcome/startup_types.h"

namespace rme::ui::controls {
    class StatusBadge;
} // namespace rme::ui::controls

class StartupButton;
class StartupCardPanel;
class StartupInfoPanel;
class StartupListBox;

wxDECLARE_EVENT(WELCOME_DIALOG_ACTION, wxCommandEvent);

class WelcomeDialog : public wxDialog {
public:
    WelcomeDialog(
        const wxString& title_text, const wxSize& size, const wxBitmap& rme_logo, const std::vector<wxString>& recent_files,
        StartupRecentCallbacks recent_callbacks = {}
    );
	~WelcomeDialog() override = default;

	std::optional<StartupLoadRequest> ConsumePendingLoadRequest();
    void RefreshConfiguredClients(const std::optional<std::string>& preserve_client_id = std::nullopt);

private:
    void BuildInterface();
    void RefreshTheme();

	void OnPreferences(wxCommandEvent& event);
    void OnClientConfig(wxCommandEvent& event);
    void OnNewMap(wxCommandEvent& event);
    void OnBrowseMap(wxCommandEvent& event);
    void OnExit(wxCommandEvent& event);
	void OnLoadRequested(wxCommandEvent& event);
	void OnRecentMapSelected(wxCommandEvent& event);
	void OnRecentMapActivated(wxCommandEvent& event);
    void OnRecentFilterChanged(wxCommandEvent& event);
    void OnRecentContextMenu(wxContextMenuEvent& event);
	void OnClientSelected(wxCommandEvent& event);
    void OnResetAutoMatch(wxCommandEvent& event);
	void OnForceLoadChanged(wxCommandEvent& event);
    void OnCharHook(wxKeyEvent& event);

    void RebuildRecentFilter();
	void RefreshRecentMapList();
	void RefreshClientList();
	void RefreshMapInfoPanel();
	void RefreshClientInfoPanel();
	void RefreshFooterState();

    void SetSelectedMapIndex(int model_index);
    void SetSelectedClientIndex(int index, rme::ui::welcome::ClientMatchMode mode);
	void AutoSelectMatchingClient();

	bool AttemptLoad(bool show_message);
	bool AddBrowsedMap(const wxString& path);
    void RemoveRecentMapAt(int model_index);
    void ClearMissingRecentMaps();
    void OpenContainingFolder(int model_index);

	void EnsurePeeked(const wxString& path);
	[[nodiscard]] const OTBMStartupPeekResult* GetSelectedMapInfo() const;
	[[nodiscard]] ClientVersion* GetSelectedClient() const;
	[[nodiscard]] StartupCompatibilityStatus GetCompatibilityStatus() const;
	[[nodiscard]] wxString BuildCompatibilityMessage() const;
    [[nodiscard]] wxString BuildCompatibilityTooltip() const;
    [[nodiscard]] int VisibleIndexToModelIndex(int visible_index) const;
    [[nodiscard]] int ModelIndexToVisibleIndex(int model_index) const;

	[[nodiscard]] int FindRecentMapIndex(const wxString& path) const;
	bool RefreshRecentEntryDiskState(StartupRecentMapEntry& entry);
	[[nodiscard]] static wxString FormatModifiedLabel(const wxString& path);
	[[nodiscard]] static std::string NormalizePathKey(const wxString& path);

	std::vector<StartupRecentMapEntry> m_recent_maps;
    std::vector<int> m_filtered_map_indices;
	std::vector<StartupConfiguredClientEntry> m_configured_clients;
	std::unordered_map<std::string, OTBMStartupPeekResult> m_peek_cache;
	std::optional<StartupLoadRequest> m_pending_load_request;
    StartupRecentCallbacks m_recent_callbacks;

    StartupCardPanel* m_toolbar_card = nullptr;
    StartupCardPanel* m_recent_card = nullptr;
    StartupCardPanel* m_map_card = nullptr;
    StartupCardPanel* m_client_card = nullptr;
    StartupCardPanel* m_available_clients_card = nullptr;
    wxPanel* m_footer_divider = nullptr;
    wxPanel* m_footer_panel = nullptr;

    wxStaticText* m_recent_count_label = nullptr;
    wxStaticText* m_client_count_label = nullptr;
    wxTextCtrl* m_recent_filter = nullptr;

    StartupButton* m_new_map_button = nullptr;
    StartupButton* m_browse_map_button = nullptr;
    StartupButton* m_client_cfg_button = nullptr;
    StartupButton* m_preferences_button = nullptr;
    StartupButton* m_exit_button = nullptr;
    StartupButton* m_reset_auto_button = nullptr;
    StartupButton* m_load_button = nullptr;

	StartupListBox* m_recent_list = nullptr;
	StartupListBox* m_client_list = nullptr;
	StartupInfoPanel* m_map_info_panel = nullptr;
	StartupInfoPanel* m_client_info_panel = nullptr;
    rme::ui::controls::StatusBadge* m_status_badge = nullptr;
	wxCheckBox* m_force_load_checkbox = nullptr;

	int m_selected_map_index = wxNOT_FOUND;
	int m_selected_client_index = wxNOT_FOUND;
    rme::ui::welcome::ClientMatchMode m_match_mode = rme::ui::welcome::ClientMatchMode::Auto;
};

#endif
