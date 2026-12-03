#include "ui/welcome_dialog.h"

#include <algorithm>
#include <format>
#include <ranges>

#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/menu.h>
#include <wx/utils.h>

#include "app/client_version.h"
#include "app/definitions.h"
#include "app/main.h"
#include "ui/controls/status_badge.h"
#include "ui/dialog_util.h"
#include "ui/dialogs/client_config/client_config_dialog.h"
#include "ui/dialogs/preferences/preferences_dialog.h"
#include "ui/theme.h"
#include "ui/welcome/startup_button.h"
#include "ui/welcome/startup_card.h"
#include "ui/welcome/startup_formatters.h"
#include "ui/welcome/startup_info_panel.h"
#include "ui/welcome/startup_list_box.h"
#include "ui/welcome/startup_recent_store.h"
#include "util/image_manager.h"

wxDEFINE_EVENT(WELCOME_DIALOG_ACTION, wxCommandEvent);

namespace {
constexpr int ID_RECENT_LIST = wxID_HIGHEST + 101;
constexpr int ID_CLIENT_LIST = wxID_HIGHEST + 102;
constexpr int ID_FORCE_LOAD = wxID_HIGHEST + 103;
constexpr int ID_LOAD_BUTTON = wxID_HIGHEST + 104;
constexpr int ID_RECENT_FILTER = wxID_HIGHEST + 105;
constexpr int ID_RESET_AUTO_MATCH = wxID_HIGHEST + 106;
constexpr int ID_CTX_LOAD_MAP = wxID_HIGHEST + 107;
constexpr int ID_CTX_OPEN_FOLDER = wxID_HIGHEST + 108;
constexpr int ID_CTX_REMOVE_RECENT = wxID_HIGHEST + 109;
constexpr int ID_CTX_CLEAR_MISSING = wxID_HIGHEST + 110;

bool DoesClientMatchMap(const ClientVersion* client, const OTBMStartupPeekResult* map_info)
{
    if (!client || !map_info || map_info->has_error) {
        return false;
    }
    return client->getOtbMajor() == map_info->items_major_version && client->getOtbId() == map_info->items_minor_version;
	}

std::vector<StartupConfiguredClientEntry> CollectConfiguredClients()
{
    std::vector<StartupConfiguredClientEntry> clients;
    const ClientVersion* latest = ClientVersion::getLatestVersion();
    for (ClientVersion* client : ClientVersion::getConfiguredVisible()) {
        clients.push_back({
            client,
            wxstr(client->getName()),
            client->getClientPath().GetFullPath(),
            client == latest,
        });
	}
    return clients;
}
} // namespace

WelcomeDialog::WelcomeDialog(
    const wxString& title_text, const wxSize& size, const wxBitmap& rme_logo, const std::vector<wxString>& recent_files,
    StartupRecentCallbacks recent_callbacks
) :
    wxDialog(nullptr, wxID_ANY, title_text, wxDefaultPosition, size, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    m_recent_callbacks(std::move(recent_callbacks))
{
	SetFont(Theme::GetFont());
	SetBackgroundColour(Theme::Get(Theme::Role::PanelBackground));
	SetForegroundColour(Theme::Get(Theme::Role::Text));
	SetMinSize(FromDIP(wxSize(1180, 720)));

    const wxIconBundle app_icons = IMAGE_MANAGER.GetIconBundle(IMAGE_EDITOR_ICON);
    if (!app_icons.IsEmpty()) {
        SetIcons(app_icons);
    } else if (rme_logo.IsOk()) {
        wxIcon fallback_icon;
        fallback_icon.CopyFromBitmap(rme_logo);
        SetIcon(fallback_icon);
	}

    m_recent_maps.reserve(recent_files.size());
    for (const auto& recent_file : recent_files) {
        m_recent_maps.push_back({
            recent_file,
            FormatModifiedLabel(recent_file),
            wxFileName::FileExists(recent_file),
            false,
		});
	}

    m_configured_clients = CollectConfiguredClients();

    BuildInterface();
    Bind(wxEVT_CHAR_HOOK, &WelcomeDialog::OnCharHook, this);

    RebuildRecentFilter();
    RefreshRecentMapList();
    RefreshClientList();
	if (!m_recent_maps.empty()) {
		SetSelectedMapIndex(0);
	} else {
        AutoSelectMatchingClient();
		RefreshMapInfoPanel();
		RefreshClientInfoPanel();
        RefreshClientList();
		RefreshFooterState();
	}

	Centre();
}

std::optional<StartupLoadRequest> WelcomeDialog::ConsumePendingLoadRequest() {
	auto request = m_pending_load_request;
	m_pending_load_request.reset();
	return request;
}

void WelcomeDialog::RefreshConfiguredClients(const std::optional<std::string>& preserve_client_id)
{
    const ClientVersionID selected_client_id = preserve_client_id.has_value()
        ? *preserve_client_id
        : (GetSelectedClient() != nullptr ? GetSelectedClient()->getID() : ClientVersionID {});

    m_configured_clients = CollectConfiguredClients();
	RefreshClientList();

	if (!selected_client_id.empty()) {
		const auto selected_it = std::ranges::find_if(m_configured_clients, [&](const auto& entry) {
			return entry.client != nullptr && entry.client->getID() == selected_client_id;
		});
		if (selected_it != m_configured_clients.end()) {
            SetSelectedClientIndex(static_cast<int>(std::distance(m_configured_clients.begin(), selected_it)), m_match_mode);
            RefreshClientList();
			return;
		}
	}

    m_match_mode = rme::ui::welcome::ClientMatchMode::Auto;
    AutoSelectMatchingClient();
    RefreshMapInfoPanel();
    RefreshClientInfoPanel();
    RefreshClientList();
    RefreshFooterState();
}

void WelcomeDialog::BuildInterface()
{
    using rme::ui::controls::StatusBadge;
    auto* root_sizer = new wxBoxSizer(wxVERTICAL);

    // 1) Action toolbar card at top (maps on left | config on right)
    m_toolbar_card = new StartupCardPanel(this, "", true);
    auto* toolbar_row = new wxBoxSizer(wxHORIZONTAL);

    m_new_map_button = new StartupButton(m_toolbar_card, wxID_NEW, "New Map", StartupButtonVariant::Secondary);
    m_new_map_button->SetIconAsset(ICON_NEW);
    m_new_map_button->SetToolTip("Create a blank map using the default client version");
    m_new_map_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnNewMap, this);
    toolbar_row->Add(m_new_map_button, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

    m_browse_map_button = new StartupButton(m_toolbar_card, wxID_OPEN, "Browse Map", StartupButtonVariant::Secondary);
    m_browse_map_button->SetIconAsset(ICON_OPEN);
    m_browse_map_button->SetToolTip("Open an OTBM map file from disk");
    m_browse_map_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnBrowseMap, this);
    toolbar_row->Add(m_browse_map_button, wxSizerFlags().CenterVertical());

    toolbar_row->AddStretchSpacer(1);

    m_client_cfg_button = new StartupButton(m_toolbar_card, wxID_ANY, "Client Config", StartupButtonVariant::Secondary);
    m_client_cfg_button->SetIconAsset(ICON_SERVER);
    m_client_cfg_button->SetToolTip("Manage client asset paths, versions, and signatures");
    m_client_cfg_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnClientConfig, this);
    toolbar_row->Add(m_client_cfg_button, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

    m_preferences_button = new StartupButton(m_toolbar_card, wxID_PREFERENCES, "Preferences", StartupButtonVariant::Secondary);
    m_preferences_button->SetIconAsset(ICON_GEAR);
    m_preferences_button->SetToolTip("Configure editor preferences, rendering, and color theme");
    m_preferences_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnPreferences, this);
    toolbar_row->Add(m_preferences_button, wxSizerFlags().CenterVertical());

    m_toolbar_card->GetBodySizer()->Add(toolbar_row, wxSizerFlags(1).Expand());
    root_sizer->Add(m_toolbar_card, wxSizerFlags().Expand().Border(wxLEFT | wxTOP | wxRIGHT, FromDIP(12)));

    // 3) Four symmetrical columns aligned to the exact same 12 DIP outer axis
    auto* columns_sizer = new wxBoxSizer(wxHORIZONTAL);

    m_recent_card = new StartupCardPanel(this, "Recent Maps");
    m_recent_count_label = new wxStaticText(m_recent_card, wxID_ANY, "0");
    m_recent_count_label->SetFont(Theme::GetFont(8, false));
    m_recent_count_label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
    m_recent_count_label->SetBackgroundColour(m_recent_card->GetBackgroundColour());
    m_recent_card->GetHeaderRightSizer()->Add(m_recent_count_label, wxSizerFlags().CenterVertical());

    m_recent_list = new StartupListBox(m_recent_card, ID_RECENT_LIST);
    m_recent_list->Bind(wxEVT_LISTBOX, &WelcomeDialog::OnRecentMapSelected, this);
    m_recent_list->Bind(wxEVT_LISTBOX_DCLICK, &WelcomeDialog::OnRecentMapActivated, this);
    m_recent_list->Bind(wxEVT_CONTEXT_MENU, &WelcomeDialog::OnRecentContextMenu, this);
    m_recent_card->GetBodySizer()->Add(m_recent_list, wxSizerFlags(1).Expand());

    m_recent_filter = new wxTextCtrl(m_recent_card, ID_RECENT_FILTER, wxEmptyString);
    m_recent_filter->SetHint("Filter recent maps...");
    m_recent_filter->SetBackgroundColour(Theme::Get(Theme::Role::Background));
    m_recent_filter->SetForegroundColour(Theme::Get(Theme::Role::Text));
    m_recent_filter->SetToolTip("Filter recent maps by filename or folder path (Esc clears)");
    m_recent_filter->Bind(wxEVT_TEXT, &WelcomeDialog::OnRecentFilterChanged, this);
    m_recent_card->GetBodySizer()->Add(m_recent_filter, wxSizerFlags().Expand().Border(wxTOP, FromDIP(8)));
    columns_sizer->Add(m_recent_card, wxSizerFlags(1).Expand().Border(wxRIGHT, FromDIP(10)));

    m_map_card = new StartupCardPanel(this, "Map Details");
    m_map_info_panel = new StartupInfoPanel(m_map_card);
    m_map_card->GetBodySizer()->Add(m_map_info_panel, wxSizerFlags(1).Expand());
    columns_sizer->Add(m_map_card, wxSizerFlags(1).Expand().Border(wxRIGHT, FromDIP(10)));

    m_client_card = new StartupCardPanel(this, "Client Details");
    m_client_info_panel = new StartupInfoPanel(m_client_card);
    m_client_card->GetBodySizer()->Add(m_client_info_panel, wxSizerFlags(1).Expand());
    columns_sizer->Add(m_client_card, wxSizerFlags(1).Expand().Border(wxRIGHT, FromDIP(10)));

    m_available_clients_card = new StartupCardPanel(this, "Available Clients");
    m_client_count_label = new wxStaticText(m_available_clients_card, wxID_ANY, "0");
    m_client_count_label->SetFont(Theme::GetFont(8, false));
    m_client_count_label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
    m_client_count_label->SetBackgroundColour(m_available_clients_card->GetBackgroundColour());
    m_available_clients_card->GetHeaderRightSizer()->Add(m_client_count_label, wxSizerFlags().CenterVertical());

    m_client_list = new StartupListBox(m_available_clients_card, ID_CLIENT_LIST);
    m_client_list->Bind(wxEVT_LISTBOX, &WelcomeDialog::OnClientSelected, this);
    m_available_clients_card->GetBodySizer()->Add(m_client_list, wxSizerFlags(1).Expand());
    columns_sizer->Add(m_available_clients_card, wxSizerFlags(1).Expand());

    root_sizer->AddSpacer(FromDIP(10));
    root_sizer->Add(columns_sizer, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, FromDIP(12)));

    // 4) Unified divider + footer bar aligned with header & cards
    m_footer_divider = new wxPanel(this, wxID_ANY);
    m_footer_divider->SetMinSize(wxSize(-1, FromDIP(1)));
    m_footer_divider->SetBackgroundColour(Theme::Get(Theme::Role::Border));
    root_sizer->AddSpacer(FromDIP(10));
    root_sizer->Add(m_footer_divider, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, FromDIP(12)));

    m_footer_panel = new wxPanel(this, wxID_ANY);
    m_footer_panel->SetBackgroundColour(Theme::Get(Theme::Role::PanelBackground));
    auto* footer_row = new wxBoxSizer(wxHORIZONTAL);

    m_exit_button = new StartupButton(m_footer_panel, wxID_EXIT, "Exit", StartupButtonVariant::Secondary);
    m_exit_button->SetIconAsset(ICON_POWER_OFF);
    m_exit_button->SetToolTip("Close Redux Map Editor (Esc)");
    m_exit_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnExit, this);
    footer_row->Add(m_exit_button, wxSizerFlags().CenterVertical());

    m_status_badge = new StatusBadge(m_footer_panel);
    m_status_badge->SetMinSize(wxSize(FromDIP(240), -1));
    footer_row->Add(m_status_badge, wxSizerFlags(1).CenterVertical().Border(wxLEFT, FromDIP(14)));

    m_reset_auto_button = new StartupButton(m_footer_panel, ID_RESET_AUTO_MATCH, "Auto-Match Client", StartupButtonVariant::Secondary);
    m_reset_auto_button->SetToolTip("Client was chosen manually; click to resume automatic client matching");
    m_reset_auto_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnResetAutoMatch, this);
    footer_row->Add(m_reset_auto_button, wxSizerFlags().CenterVertical().Border(wxLEFT | wxRIGHT, FromDIP(10)));

    m_force_load_checkbox = new wxCheckBox(m_footer_panel, ID_FORCE_LOAD, "Force Load");
    m_force_load_checkbox->SetForegroundColour(Theme::Get(Theme::Role::Text));
    m_force_load_checkbox->SetBackgroundColour(m_footer_panel->GetBackgroundColour());
    m_force_load_checkbox->Bind(wxEVT_CHECKBOX, &WelcomeDialog::OnForceLoadChanged, this);
    footer_row->Add(m_force_load_checkbox, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(12)));

    m_load_button = new StartupButton(m_footer_panel, ID_LOAD_BUTTON, "Load Map", StartupButtonVariant::Primary);
    m_load_button->SetIconAsset(ICON_OPEN);
    m_load_button->SetToolTip("Open the selected map with the active client (Enter)");
    m_load_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnLoadRequested, this);
    footer_row->Add(m_load_button, wxSizerFlags().CenterVertical());

    m_footer_panel->SetSizer(footer_row);
    root_sizer->AddSpacer(FromDIP(10));
    root_sizer->Add(m_footer_panel, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12)));

    SetSizer(root_sizer);
}

void WelcomeDialog::RefreshTheme()
{
    Freeze();

    SetBackgroundColour(Theme::Get(Theme::Role::PanelBackground));
    SetForegroundColour(Theme::Get(Theme::Role::Text));

    if (m_toolbar_card) {
        m_toolbar_card->RefreshTheme();
    }
    if (m_recent_card) {
        m_recent_card->RefreshTheme();
    }
    if (m_map_card) {
        m_map_card->RefreshTheme();
    }
    if (m_client_card) {
        m_client_card->RefreshTheme();
    }
    if (m_available_clients_card) {
        m_available_clients_card->RefreshTheme();
    }

    if (m_footer_divider) {
        m_footer_divider->SetBackgroundColour(Theme::Get(Theme::Role::Border));
    }
    if (m_recent_count_label && m_recent_card) {
        m_recent_count_label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_recent_count_label->SetBackgroundColour(m_recent_card->GetBackgroundColour());
    }
    if (m_client_count_label && m_available_clients_card) {
        m_client_count_label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_client_count_label->SetBackgroundColour(m_available_clients_card->GetBackgroundColour());
    }
    if (m_recent_filter) {
        m_recent_filter->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_recent_filter->SetForegroundColour(Theme::Get(Theme::Role::Text));
    }

    for (StartupButton* btn :
         {m_new_map_button, m_browse_map_button, m_client_cfg_button, m_preferences_button, m_exit_button, m_reset_auto_button,
          m_load_button}) {
        if (btn) {
            btn->RefreshTheme();
	}
}

    if (m_recent_list) {
        m_recent_list->RefreshTheme();
    }
    if (m_client_list) {
        m_client_list->RefreshTheme();
    }
    if (m_footer_panel) {
        m_footer_panel->SetBackgroundColour(Theme::Get(Theme::Role::PanelBackground));
    }
    if (m_force_load_checkbox && m_footer_panel) {
        m_force_load_checkbox->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_force_load_checkbox->SetBackgroundColour(m_footer_panel->GetBackgroundColour());
    }

    if (m_map_info_panel) {
        m_map_info_panel->RefreshTheme();
    }
    if (m_client_info_panel) {
        m_client_info_panel->RefreshTheme();
    }
    RefreshMapInfoPanel();
    RefreshClientInfoPanel();
    RefreshClientList();
    if (m_status_badge) {
        m_status_badge->RefreshTheme();
    }
    RefreshFooterState();

    Thaw();
    Refresh();
}

void WelcomeDialog::OnPreferences(wxCommandEvent& WXUNUSED(event))
{
    rme::ui::dialogs::PreferencesDialog dlg(this);
    dlg.ShowModal();
    RefreshTheme();
    RefreshConfiguredClients();
}

void WelcomeDialog::OnClientConfig(wxCommandEvent& WXUNUSED(event))
{
    const ClientVersionID selected_client_id = GetSelectedClient() != nullptr ? GetSelectedClient()->getID() : ClientVersionID {};
    rme::ui::dialogs::ClientConfigDialog dlg(this);
    dlg.ShowModal();
    RefreshConfiguredClients(selected_client_id);
}

void WelcomeDialog::OnNewMap(wxCommandEvent& WXUNUSED(event)) {
	auto* new_event = new wxCommandEvent(WELCOME_DIALOG_ACTION, wxID_NEW);
	if (const ClientVersion* selected_client = GetSelectedClient()) {
		new_event->SetString(wxstr(selected_client->getID()));
	}
	QueueEvent(new_event);
}

void WelcomeDialog::OnBrowseMap(wxCommandEvent& WXUNUSED(event)) {
	wxFileDialog file_dialog(this, "Open map file", "", "", MAP_LOAD_FILE_WILDCARD, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (file_dialog.ShowModal() == wxID_OK) {
		AddBrowsedMap(file_dialog.GetPath());
	}
}

void WelcomeDialog::OnExit(wxCommandEvent& WXUNUSED(event)) {
	Close(true);
}

void WelcomeDialog::OnLoadRequested(wxCommandEvent& WXUNUSED(event)) {
	AttemptLoad(true);
}

void WelcomeDialog::OnRecentMapSelected(wxCommandEvent& WXUNUSED(event)) {
    const int model_index = VisibleIndexToModelIndex(m_recent_list->GetSelection());
    SetSelectedMapIndex(model_index);
}

void WelcomeDialog::OnRecentMapActivated(wxCommandEvent& WXUNUSED(event)) {
	AttemptLoad(true);
}

void WelcomeDialog::OnRecentFilterChanged(wxCommandEvent& WXUNUSED(event))
{
    RebuildRecentFilter();
    RefreshRecentMapList();
    if (ModelIndexToVisibleIndex(m_selected_map_index) == wxNOT_FOUND) {
        SetSelectedMapIndex(!m_filtered_map_indices.empty() ? m_filtered_map_indices.front() : wxNOT_FOUND);
    }
}

void WelcomeDialog::OnRecentContextMenu(wxContextMenuEvent& WXUNUSED(event))
{
    const int visible_index = m_recent_list->GetSelection();
    const int model_index = VisibleIndexToModelIndex(visible_index);
    const bool has_selection = model_index != wxNOT_FOUND && model_index < static_cast<int>(m_recent_maps.size());
    const bool has_missing = std::ranges::any_of(m_recent_maps, [](const StartupRecentMapEntry& entry) { return !entry.exists; });

    if (!has_selection && !has_missing) {
        return;
    }

    wxMenu menu;
    if (has_selection) {
        const auto& selected = m_recent_maps[static_cast<size_t>(model_index)];
        auto* load_item = menu.Append(ID_CTX_LOAD_MAP, "Load Map");
        load_item->Enable(selected.exists && m_load_button && m_load_button->IsEnabled());
        menu.Append(ID_CTX_OPEN_FOLDER, "Open Containing Folder");
        menu.Append(ID_CTX_REMOVE_RECENT, "Remove from Recent Maps");
    }
    if (has_missing) {
        if (has_selection) {
            menu.AppendSeparator();
        }
        menu.Append(ID_CTX_CLEAR_MISSING, "Clear Missing Maps");
    }

    menu.Bind(wxEVT_MENU, [this, model_index](wxCommandEvent& evt) {
        switch (evt.GetId()) {
            case ID_CTX_LOAD_MAP:
                AttemptLoad(true);
                break;
            case ID_CTX_OPEN_FOLDER:
                OpenContainingFolder(model_index);
                break;
            case ID_CTX_REMOVE_RECENT:
                RemoveRecentMapAt(model_index);
                break;
            case ID_CTX_CLEAR_MISSING:
                ClearMissingRecentMaps();
                break;
            default:
                break;
        }
    });

    m_recent_list->PopupMenu(&menu);
}

void WelcomeDialog::OnClientSelected(wxCommandEvent& WXUNUSED(event)) {
    SetSelectedClientIndex(m_client_list->GetSelection(), rme::ui::welcome::ClientMatchMode::Manual);
}

void WelcomeDialog::OnResetAutoMatch(wxCommandEvent& WXUNUSED(event))
{
    m_match_mode = rme::ui::welcome::ClientMatchMode::Auto;
    AutoSelectMatchingClient();
    RefreshMapInfoPanel();
    RefreshClientInfoPanel();
    RefreshClientList();
    RefreshFooterState();
}

void WelcomeDialog::OnForceLoadChanged(wxCommandEvent& WXUNUSED(event)) {
	RefreshFooterState();
}

void WelcomeDialog::OnCharHook(wxKeyEvent& event)
{
    const int key = event.GetKeyCode();
    wxWindow* focused = FindFocus();

    if (key == WXK_ESCAPE) {
        if (m_recent_filter && !m_recent_filter->GetValue().IsEmpty()) {
            m_recent_filter->Clear();
            return;
        }
        Close(true);
        return;
    }

    if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
        if (focused == m_recent_filter) {
            if (!m_filtered_map_indices.empty() && m_recent_list) {
                m_recent_list->SetFocus();
            }
            return;
        }
        if (focused == m_exit_button || focused == m_new_map_button || focused == m_browse_map_button || focused == m_client_cfg_button
            || focused == m_preferences_button || focused == m_reset_auto_button) {
	event.Skip();
            return;
        }
        if (m_load_button && m_load_button->IsEnabled()) {
            AttemptLoad(true);
            return;
        }
    }

    if ((key == WXK_DELETE || key == WXK_BACK) && focused == m_recent_list) {
        const int model_index = VisibleIndexToModelIndex(m_recent_list->GetSelection());
        if (model_index != wxNOT_FOUND) {
            RemoveRecentMapAt(model_index);
            return;
        }
    }

    event.Skip();
}

void WelcomeDialog::RebuildRecentFilter()
{
    m_filtered_map_indices.clear();
    const std::string query = m_recent_filter ? nstr(m_recent_filter->GetValue()) : std::string {};
    for (size_t i = 0; i < m_recent_maps.size(); ++i) {
        if (rme::ui::welcome::MatchesRecentFilter(nstr(m_recent_maps[i].path), query)) {
            m_filtered_map_indices.push_back(static_cast<int>(i));
        }
    }

    if (m_recent_count_label) {
        const wxString count_text = query.empty() ? wxstr(std::format("{}", m_recent_maps.size()))
                                                  : wxstr(std::format("{} / {}", m_filtered_map_indices.size(), m_recent_maps.size()));
        m_recent_count_label->SetLabelText(count_text);
        if (m_recent_card) {
            m_recent_card->Layout();
        }
    }
}

void WelcomeDialog::RefreshRecentMapList() {
	std::vector<StartupListItem> items;
    items.reserve(m_filtered_map_indices.size());

    for (const int model_index : m_filtered_map_indices) {
        const auto& map_entry = m_recent_maps[static_cast<size_t>(model_index)];
        const auto display = rme::ui::welcome::FormatMapListDisplay(nstr(map_entry.path));
        const std::string secondary
            = rme::ui::welcome::FormatSecondaryRecentLine(display.folderSummary, nstr(map_entry.modified_label), map_entry.exists);

        wxString tooltip = map_entry.path;
        if (!map_entry.exists) {
            tooltip += "\nFile was not found on disk. Right-click to remove or clear missing entries.";
        } else {
            tooltip += "\nDouble-click to open";
        }

		items.push_back({
            wxstr(display.fileName),
            wxstr(secondary),
            map_entry.exists ? wxString() : wxString("Missing"),
            map_entry.exists ? wxNullColour : Theme::Get(Theme::Role::Warning),
            tooltip,
			std::string(ICON_FILE),
            wxNullColour,
            !map_entry.exists,
		});
	}

	m_recent_list->SetItems(std::move(items));
    const int visible_sel = ModelIndexToVisibleIndex(m_selected_map_index);
    m_recent_list->SetSelection(visible_sel);
    if (visible_sel != wxNOT_FOUND && !m_recent_list->IsRowVisible(static_cast<size_t>(visible_sel))) {
        m_recent_list->ScrollToRow(static_cast<size_t>(visible_sel));
	}
}

void WelcomeDialog::RefreshClientList() {
    const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
	std::vector<StartupListItem> items;
	items.reserve(m_configured_clients.size());

	for (const auto& client_entry : m_configured_clients) {
        const bool matches_map = DoesClientMatchMap(client_entry.client, map_info);
        wxString badge_text;
        wxColour badge_colour = wxNullColour;
        if (client_entry.is_default && matches_map) {
            badge_text = "Default | Match";
            badge_colour = Theme::Get(Theme::Role::Success);
        } else if (matches_map) {
            badge_text = "Match";
            badge_colour = Theme::Get(Theme::Role::Success);
        } else if (client_entry.is_default) {
            badge_text = "Default";
            badge_colour = Theme::Get(Theme::Role::PrimaryButton);
        }

        wxString subtitle = FormatStartupClientPath(client_entry.client_path);
        if (client_entry.client) {
            const wxString ver_type
                = wxstr(std::format("{} | {} | {}", client_entry.client->getVersion(), client_entry.client->getConfigType(), nstr(subtitle))
                );
            subtitle = ver_type;
        }

		items.push_back({
			client_entry.name,
            subtitle,
            badge_text,
            badge_colour,
            client_entry.client_path,
			std::string(ICON_HARD_DRIVE),
            wxNullColour,
            false,
		});
	}

	m_client_list->SetItems(std::move(items));
    if (m_client_count_label) {
        m_client_count_label->SetLabelText(wxstr(std::format("{}", m_configured_clients.size())));
        if (m_available_clients_card) {
            m_available_clients_card->Layout();
        }
    }

	if (m_selected_client_index != wxNOT_FOUND && m_selected_client_index < static_cast<int>(m_configured_clients.size())) {
		m_client_list->SetSelection(m_selected_client_index);
        if (!m_client_list->IsRowVisible(static_cast<size_t>(m_selected_client_index))) {
            m_client_list->ScrollToRow(static_cast<size_t>(m_selected_client_index));
        }
    }
    if (m_available_clients_card) {
        m_available_clients_card->Layout();
        m_available_clients_card->Refresh();
    }
}

void WelcomeDialog::RefreshMapInfoPanel() {
    m_map_info_panel->SetFields(BuildStartupMapFields(GetSelectedMapInfo(), GetSelectedClient()));
    if (m_map_card) {
        m_map_card->Layout();
        m_map_card->Refresh();
    }
}

void WelcomeDialog::RefreshClientInfoPanel() {
    m_client_info_panel->SetFields(BuildStartupClientFields(GetSelectedClient(), GetSelectedMapInfo()));
    if (m_client_card) {
        m_client_card->Layout();
        m_client_card->Refresh();
    }
    Layout();
}

void WelcomeDialog::RefreshFooterState() {
    using rme::ui::controls::StatusSeverity;
	const StartupCompatibilityStatus status = GetCompatibilityStatus();

    StatusSeverity severity = StatusSeverity::Success;
    if (status == StartupCompatibilityStatus::ForceRequired || status == StartupCompatibilityStatus::Forced) {
        severity = StatusSeverity::Warning;
    } else if (status == StartupCompatibilityStatus::MapError) {
        severity = StatusSeverity::Error;
    }

    if (m_status_badge) {
        m_status_badge->SetStatus(BuildCompatibilityMessage(), severity);
        m_status_badge->SetToolTip(BuildCompatibilityTooltip());
    }

	const bool mismatch = status == StartupCompatibilityStatus::ForceRequired || status == StartupCompatibilityStatus::Forced;
	if (!mismatch && m_force_load_checkbox->GetValue()) {
		m_force_load_checkbox->SetValue(false);
	}
	m_force_load_checkbox->Enable(mismatch);
    m_force_load_checkbox->SetToolTip(
        mismatch ? "Bypass client items version check and load the map using the selected client anyway (sprites/item IDs may differ)"
                 : "Only needed when the selected client does not match the map OTBM items version"
    );

    if (m_reset_auto_button) {
        const bool show_reset = m_match_mode == rme::ui::welcome::ClientMatchMode::Manual && m_selected_map_index != wxNOT_FOUND;
        m_reset_auto_button->Show(show_reset);
    }

	const bool can_load = status == StartupCompatibilityStatus::Compatible || status == StartupCompatibilityStatus::Forced;
	m_load_button->Enable(can_load);

    if (m_footer_panel) {
        m_footer_panel->Layout();
    }
	Layout();
}

void WelcomeDialog::SetSelectedMapIndex(int model_index)
{
    if (model_index < 0 || model_index >= static_cast<int>(m_recent_maps.size())) {
		m_selected_map_index = wxNOT_FOUND;
		m_recent_list->SetSelection(wxNOT_FOUND);
	} else {
        m_selected_map_index = model_index;
        auto& entry = m_recent_maps[static_cast<size_t>(model_index)];
        if (RefreshRecentEntryDiskState(entry)) {
            RefreshRecentMapList();
        } else {
            m_recent_list->SetSelection(ModelIndexToVisibleIndex(model_index));
        }
        if (entry.exists) {
            EnsurePeeked(entry.path);
        }
	}

	AutoSelectMatchingClient();
	RefreshMapInfoPanel();
	RefreshClientInfoPanel();
    RefreshClientList();
	RefreshFooterState();
}

void WelcomeDialog::SetSelectedClientIndex(int index, rme::ui::welcome::ClientMatchMode mode)
{
	if (index < 0 || index >= static_cast<int>(m_configured_clients.size())) {
		m_selected_client_index = wxNOT_FOUND;
		m_client_list->SetSelection(wxNOT_FOUND);
	} else {
		m_selected_client_index = index;
		m_client_list->SetSelection(index);
        if (!m_client_list->IsRowVisible(static_cast<size_t>(index))) {
            m_client_list->ScrollToRow(static_cast<size_t>(index));
        }
    }

    m_match_mode = mode;
    RefreshMapInfoPanel();
	RefreshClientInfoPanel();
	RefreshFooterState();
}

void WelcomeDialog::AutoSelectMatchingClient() {
    if (m_configured_clients.empty()) {
        m_selected_client_index = wxNOT_FOUND;
        m_client_list->SetSelection(wxNOT_FOUND);
		return;
	}

    std::vector<rme::ui::welcome::StartupClientCandidate> candidates;
    candidates.reserve(m_configured_clients.size());
    for (const auto& entry : m_configured_clients) {
        candidates.push_back({
            entry.client ? entry.client->getOtbMajor() : 0,
            entry.client ? entry.client->getOtbId() : 0,
            entry.is_default,
		});
	}

    const OTBMStartupPeekResult* info = GetSelectedMapInfo();
    const std::optional<uint32_t> major = (info && !info->has_error) ? std::optional<uint32_t>(info->items_major_version) : std::nullopt;
    const std::optional<uint32_t> minor = (info && !info->has_error) ? std::optional<uint32_t>(info->items_minor_version) : std::nullopt;
    const std::optional<size_t> manual_idx
        = m_selected_client_index >= 0 ? std::optional<size_t>(static_cast<size_t>(m_selected_client_index)) : std::nullopt;

    const std::optional<size_t> chosen = rme::ui::welcome::SelectStartupClientIndex(candidates, major, minor, manual_idx, m_match_mode);

    m_selected_client_index = chosen.has_value() ? static_cast<int>(*chosen) : wxNOT_FOUND;
    m_client_list->SetSelection(m_selected_client_index);
    if (m_selected_client_index != wxNOT_FOUND && !m_client_list->IsRowVisible(static_cast<size_t>(m_selected_client_index))) {
        m_client_list->ScrollToRow(static_cast<size_t>(m_selected_client_index));
	}
}

bool WelcomeDialog::AttemptLoad(bool show_message) {
    if (m_selected_map_index == wxNOT_FOUND || m_selected_map_index >= static_cast<int>(m_recent_maps.size())) {
		if (show_message) {
			DialogUtil::PopupDialog(this, "Load Map", "Select a map before loading.", wxOK | wxICON_INFORMATION);
        }
        return false;
    }

    const auto& entry = m_recent_maps[static_cast<size_t>(m_selected_map_index)];
    if (!entry.exists || !wxFileName::FileExists(entry.path)) {
        if (show_message) {
            DialogUtil::PopupDialog(this, "Load Map", "The selected map file does not exist on disk.", wxOK | wxICON_WARNING);
		}
		return false;
	}

	ClientVersion* selected_client = GetSelectedClient();
	if (!selected_client) {
		if (show_message) {
			DialogUtil::PopupDialog(this, "Load Map", "Select a configured client before loading.", wxOK | wxICON_INFORMATION);
		}
		return false;
	}

	const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
	if (!map_info || map_info->has_error) {
		if (show_message) {
            const wxString error_message = (map_info != nullptr && !map_info->error_message.empty())
                ? map_info->error_message
                : wxString("The selected map could not be read.");
			DialogUtil::PopupDialog(this, "Load Map", error_message, wxOK | wxICON_WARNING);
		}
		return false;
	}

	const StartupCompatibilityStatus status = GetCompatibilityStatus();
	if (status == StartupCompatibilityStatus::ForceRequired) {
		if (show_message) {
            DialogUtil::PopupDialog(
                this, "Client Mismatch", "The selected client does not match the map items version. Enable Force Load to continue.",
                wxOK | wxICON_WARNING
            );
		}
		return false;
	}

	m_pending_load_request = StartupLoadRequest {
        entry.path,
		MapLoadOptions {
			.selected_client_id = selected_client->getID(),
			.force_client_mismatch = status == StartupCompatibilityStatus::Forced,
		},
	};

	auto* open_event = new wxCommandEvent(WELCOME_DIALOG_ACTION, wxID_OPEN);
	open_event->SetString(m_pending_load_request->map_path);
	QueueEvent(open_event);
	return true;
}

bool WelcomeDialog::AddBrowsedMap(const wxString& path) {
	const int existing_index = FindRecentMapIndex(path);
	if (existing_index != wxNOT_FOUND) {
        m_recent_maps[static_cast<size_t>(existing_index)].exists = wxFileName::FileExists(path);
        if (m_recent_filter && !m_recent_filter->GetValue().IsEmpty()
            && !rme::ui::welcome::MatchesRecentFilter(nstr(path), nstr(m_recent_filter->GetValue()))) {
            m_recent_filter->ChangeValue(wxEmptyString);
        }
        RebuildRecentFilter();
        RefreshRecentMapList();
		SetSelectedMapIndex(existing_index);
		return true;
	}

    m_recent_maps.insert(
        m_recent_maps.begin(),
        StartupRecentMapEntry {
		path,
		FormatModifiedLabel(path),
            wxFileName::FileExists(path),
		true,
        }
    );
    if (m_recent_maps.size() > rme::ui::welcome::kWelcomeRecentMapsLimit) {
        m_recent_maps.resize(rme::ui::welcome::kWelcomeRecentMapsLimit);
    }

    if (m_recent_filter && !m_recent_filter->GetValue().IsEmpty()
        && !rme::ui::welcome::MatchesRecentFilter(nstr(path), nstr(m_recent_filter->GetValue()))) {
        m_recent_filter->ChangeValue(wxEmptyString);
    }
    RebuildRecentFilter();
	RefreshRecentMapList();
	SetSelectedMapIndex(0);
	return true;
}

void WelcomeDialog::RemoveRecentMapAt(int model_index)
{
    if (model_index < 0 || model_index >= static_cast<int>(m_recent_maps.size())) {
        return;
    }

    const wxString removed_path = m_recent_maps[static_cast<size_t>(model_index)].path;
    const bool was_ephemeral = m_recent_maps[static_cast<size_t>(model_index)].ephemeral;
    m_recent_maps.erase(m_recent_maps.begin() + model_index);
    m_peek_cache.erase(NormalizePathKey(removed_path));

    if (!was_ephemeral && m_recent_callbacks.remove_recent_file) {
        m_recent_callbacks.remove_recent_file(removed_path);
    }

    RebuildRecentFilter();
    const int next_index = !m_filtered_map_indices.empty() ? m_filtered_map_indices.front() : wxNOT_FOUND;
    m_selected_map_index = next_index;
    RefreshRecentMapList();
    SetSelectedMapIndex(next_index);
}

void WelcomeDialog::ClearMissingRecentMaps()
{
    for (auto& entry : m_recent_maps) {
        RefreshRecentEntryDiskState(entry);
    }
    std::erase_if(m_recent_maps, [this](const StartupRecentMapEntry& entry) {
        if (!entry.exists) {
            m_peek_cache.erase(NormalizePathKey(entry.path));
            return true;
        }
        return false;
    });

    if (m_recent_callbacks.clear_missing_recent_files) {
        m_recent_callbacks.clear_missing_recent_files();
    }

    RebuildRecentFilter();
    const int next_index = !m_filtered_map_indices.empty() ? m_filtered_map_indices.front() : wxNOT_FOUND;
    m_selected_map_index = next_index;
    RefreshRecentMapList();
    SetSelectedMapIndex(next_index);
}

void WelcomeDialog::OpenContainingFolder(int model_index)
{
    if (model_index < 0 || model_index >= static_cast<int>(m_recent_maps.size())) {
        return;
    }

    const wxFileName fn(m_recent_maps[static_cast<size_t>(model_index)].path);
    const wxString dir = fn.GetPath();
    if (!dir.empty() && wxDirExists(dir)) {
        wxLaunchDefaultApplication(dir);
    }
}

void WelcomeDialog::EnsurePeeked(const wxString& path) {
	const std::string key = NormalizePathKey(path);
	if (m_peek_cache.contains(key)) {
		return;
	}

	OTBMStartupPeekResult peek_result;
	if (!IOMapOTBM::peekStartupInfo(FileName(path), peek_result) && !peek_result.has_error) {
		peek_result.has_error = true;
		peek_result.error_message = "Could not read the selected map.";
	}
	m_peek_cache.emplace(key, std::move(peek_result));
}

const OTBMStartupPeekResult* WelcomeDialog::GetSelectedMapInfo() const {
	if (m_selected_map_index == wxNOT_FOUND || m_selected_map_index >= static_cast<int>(m_recent_maps.size())) {
		return nullptr;
	}

    const auto key = NormalizePathKey(m_recent_maps[static_cast<size_t>(m_selected_map_index)].path);
	const auto it = m_peek_cache.find(key);
	return it != m_peek_cache.end() ? &it->second : nullptr;
}

ClientVersion* WelcomeDialog::GetSelectedClient() const {
	if (m_selected_client_index == wxNOT_FOUND || m_selected_client_index >= static_cast<int>(m_configured_clients.size())) {
		return nullptr;
	}
    return m_configured_clients[static_cast<size_t>(m_selected_client_index)].client;
}

StartupCompatibilityStatus WelcomeDialog::GetCompatibilityStatus() const {
    if (m_selected_map_index != wxNOT_FOUND && m_selected_map_index < static_cast<int>(m_recent_maps.size())
        && !m_recent_maps[static_cast<size_t>(m_selected_map_index)].exists) {
        return StartupCompatibilityStatus::MapError;
    }

	const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
	ClientVersion* client = GetSelectedClient();

	if (!map_info || !client) {
		return StartupCompatibilityStatus::MissingSelection;
	}
	if (map_info->has_error) {
		return StartupCompatibilityStatus::MapError;
	}

    const bool matches = DoesClientMatchMap(client, map_info);
	if (matches) {
		return StartupCompatibilityStatus::Compatible;
	}
	return m_force_load_checkbox->GetValue() ? StartupCompatibilityStatus::Forced : StartupCompatibilityStatus::ForceRequired;
}

wxString WelcomeDialog::BuildCompatibilityMessage() const {
    if (m_selected_map_index != wxNOT_FOUND && m_selected_map_index < static_cast<int>(m_recent_maps.size())
        && !m_recent_maps[static_cast<size_t>(m_selected_map_index)].exists) {
        return "Selected map file is missing on disk. Right-click to remove.";
    }

	const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
	ClientVersion* client = GetSelectedClient();

	if (m_recent_maps.empty()) {
        return "No recent maps yet. Browse for a map or create a new one.";
	}
	if (!map_info) {
        return "Select a map to inspect compatibility.";
	}
	if (map_info->has_error) {
        return "Map header unreadable. Select a valid OTBM file.";
	}
	if (!client) {
        return "Configure or select a client to continue.";
	}

	switch (GetCompatibilityStatus()) {
		case StartupCompatibilityStatus::Compatible:
            return "Client matches map items version. Ready to load.";
		case StartupCompatibilityStatus::Forced:
            return "Client mismatch ignored (Force Load enabled).";
		case StartupCompatibilityStatus::ForceRequired:
			return wxstr(std::format(
                "Mismatch: map expects {}.{}, client provides {}.{}. Enable Force Load.", map_info->items_major_version,
                map_info->items_minor_version, client->getOtbMajor(), client->getOtbId()
			));
		case StartupCompatibilityStatus::MapError:
            return "Map header unreadable. Select a valid OTBM file.";
		case StartupCompatibilityStatus::MissingSelection:
		default:
            return "Select both a map and a configured client.";
	}
}

wxString WelcomeDialog::BuildCompatibilityTooltip() const
{
    const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
    ClientVersion* client = GetSelectedClient();
    if (map_info && !map_info->has_error && client && GetCompatibilityStatus() == StartupCompatibilityStatus::ForceRequired) {
        return wxstr(std::format(
            "Map header expects items {}.{} while client '{}' provides {}.{}. Enable Force Load to load anyway.",
            map_info->items_major_version, map_info->items_minor_version, client->getName(), client->getOtbMajor(), client->getOtbId()
        ));
    }
    return BuildCompatibilityMessage();
}

int WelcomeDialog::VisibleIndexToModelIndex(int visible_index) const
{
    if (visible_index < 0 || visible_index >= static_cast<int>(m_filtered_map_indices.size())) {
        return wxNOT_FOUND;
    }
    return m_filtered_map_indices[static_cast<size_t>(visible_index)];
}

int WelcomeDialog::ModelIndexToVisibleIndex(int model_index) const
{
    if (model_index == wxNOT_FOUND) {
        return wxNOT_FOUND;
    }
    const auto it = std::ranges::find(m_filtered_map_indices, model_index);
    if (it == m_filtered_map_indices.end()) {
        return wxNOT_FOUND;
    }
    return static_cast<int>(std::distance(m_filtered_map_indices.begin(), it));
}

int WelcomeDialog::FindRecentMapIndex(const wxString& path) const {
	const std::string normalized_path = NormalizePathKey(path);
	for (size_t index = 0; index < m_recent_maps.size(); ++index) {
		if (NormalizePathKey(m_recent_maps[index].path) == normalized_path) {
			return static_cast<int>(index);
		}
	}
	return wxNOT_FOUND;
}

bool WelcomeDialog::RefreshRecentEntryDiskState(StartupRecentMapEntry& entry)
{
    const bool existsNow = wxFileName::FileExists(entry.path);
    if (existsNow == entry.exists) {
        return false;
    }
    entry.exists = existsNow;
    entry.modified_label = FormatModifiedLabel(entry.path);
    m_peek_cache.erase(NormalizePathKey(entry.path));
    return true;
}

wxString WelcomeDialog::FormatModifiedLabel(const wxString& path) {
	wxFileName filename(path);
    if (!filename.FileExists()) {
        return wxString("Missing");
    }
	wxDateTime modified_time;
    return filename.GetTimes(nullptr, &modified_time, nullptr) ? modified_time.Format("%Y-%m-%d %H:%M") : wxString("Unknown date");
}

std::string WelcomeDialog::NormalizePathKey(const wxString& path) {
    return rme::ui::welcome::NormalizeRecentPathKey(nstr(path));
}
