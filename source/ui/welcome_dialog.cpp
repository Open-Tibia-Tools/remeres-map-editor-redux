#include "ui/welcome_dialog.h"
#include "ui/dialog_util.h"

#include <algorithm>
#include <format>
#include <ranges>

#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/statline.h>

#include "app/client_version.h"
#include "app/definitions.h"
#include "app/main.h"
#include "ui/dialogs/client_config/client_config_dialog.h"
#include "ui/dialogs/preferences/preferences_dialog.h"
#include "ui/theme.h"
#include "ui/welcome/startup_button.h"
#include "ui/welcome/startup_card.h"
#include "ui/welcome/startup_formatters.h"
#include "ui/welcome/startup_info_panel.h"
#include "ui/welcome/startup_list_box.h"
#include "util/image_manager.h"

wxDEFINE_EVENT(WELCOME_DIALOG_ACTION, wxCommandEvent);

namespace {
constexpr int ID_RECENT_LIST = wxID_HIGHEST + 101;
constexpr int ID_CLIENT_LIST = wxID_HIGHEST + 102;
constexpr int ID_FORCE_LOAD = wxID_HIGHEST + 103;
constexpr int ID_LOAD_BUTTON = wxID_HIGHEST + 104;

wxString BuildHeaderTitle(const wxString& title_text, const wxString& version_text) {
	if (version_text.empty()) {
		return title_text;
	}

	wxString compact_version = version_text;
	if (compact_version.StartsWith("Version ")) {
		compact_version = compact_version.AfterFirst(' ');
	}

	return compact_version.empty() ? title_text : title_text + " " + compact_version;
}
}

WelcomeDialog::WelcomeDialog(const wxString& title_text, const wxString& version_text, const wxSize& size, const wxBitmap& rme_logo, const std::vector<wxString>& recent_files) :
	wxDialog(nullptr, wxID_ANY, title_text, wxDefaultPosition, size, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
	SetBackgroundColour(Theme::Get(Theme::Role::PanelBackground));
	SetForegroundColour(Theme::Get(Theme::Role::Text));
	SetMinSize(FromDIP(wxSize(1180, 720)));

	for (const auto& recent_file : recent_files) {
		m_recent_maps.push_back({ recent_file, FormatModifiedLabel(recent_file), false });
	}

	for (ClientVersion* client : ClientVersion::getConfiguredVisible()) {
		m_configured_clients.push_back({
			client,
			wxstr(client->getName()),
			client->getClientPath().GetFullPath(),
		});
	}

	BuildInterface(title_text, version_text, rme_logo);
	Bind(wxEVT_SIZE, &WelcomeDialog::OnSize, this);

	if (!m_configured_clients.empty()) {
		const ClientVersion* latest = ClientVersion::getLatestVersion();
		const auto latest_it = std::ranges::find_if(m_configured_clients, [latest](const auto& entry) {
			return entry.client == latest;
		});
		const int default_client_index = latest_it != m_configured_clients.end() ? static_cast<int>(std::distance(m_configured_clients.begin(), latest_it)) : 0;
		SetSelectedClientIndex(default_client_index, false);
	}

	if (!m_recent_maps.empty()) {
		SetSelectedMapIndex(0);
	} else {
		RefreshMapInfoPanel();
		RefreshClientInfoPanel();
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

    m_configured_clients.clear();
	for (ClientVersion* client : ClientVersion::getConfiguredVisible()) {
		m_configured_clients.push_back({
			client,
			wxstr(client->getName()),
			client->getClientPath().GetFullPath(),
		});
	}

	RefreshClientList();

	if (!selected_client_id.empty()) {
		const auto selected_it = std::ranges::find_if(m_configured_clients, [&](const auto& entry) {
			return entry.client != nullptr && entry.client->getID() == selected_client_id;
		});
		if (selected_it != m_configured_clients.end()) {
			SetSelectedClientIndex(static_cast<int>(std::distance(m_configured_clients.begin(), selected_it)), m_has_manual_client_selection);
			return;
		}
	}

	if (!m_configured_clients.empty()) {
		const ClientVersion* latest = ClientVersion::getLatestVersion();
		const auto latest_it = std::ranges::find_if(m_configured_clients, [latest](const auto& entry) {
			return entry.client == latest;
		});
		const int fallback_index = latest_it != m_configured_clients.end() ? static_cast<int>(std::distance(m_configured_clients.begin(), latest_it)) : 0;
		SetSelectedClientIndex(fallback_index, false);
	} else {
		SetSelectedClientIndex(wxNOT_FOUND, false);
	}
}

void WelcomeDialog::BuildInterface(const wxString& title_text, const wxString& version_text, const wxBitmap& rme_logo) {
	auto* root_sizer = new wxBoxSizer(wxVERTICAL);

	auto* header_panel = new wxPanel(this, wxID_ANY);
	header_panel->SetBackgroundColour(Theme::Get(Theme::Role::RaisedSurface));
	auto* header_sizer = new wxBoxSizer(wxHORIZONTAL);

	auto* logo = new wxStaticBitmap(header_panel, wxID_ANY, rme_logo);
	header_sizer->Add(logo, wxSizerFlags().CenterVertical().Border(wxALL, FromDIP(14)));

	auto* title_sizer = new wxBoxSizer(wxVERTICAL);
	auto* title_label = new wxStaticText(header_panel, wxID_ANY, BuildHeaderTitle(title_text, version_text));
	title_label->SetFont(Theme::GetFont(15, true));
	title_label->SetForegroundColour(Theme::Get(Theme::Role::Text));
	title_label->SetBackgroundColour(header_panel->GetBackgroundColour());
	title_sizer->Add(title_label, wxSizerFlags().Border(wxBOTTOM, FromDIP(2)));

	auto* subtitle_label = new wxStaticText(header_panel, wxID_ANY, "Welcome back. Pick a map, confirm the client, and load when you are ready.");
	subtitle_label->SetFont(Theme::GetFont(9, false));
	subtitle_label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
	subtitle_label->SetBackgroundColour(header_panel->GetBackgroundColour());
	title_sizer->Add(subtitle_label, 0);

	header_sizer->Add(title_sizer, wxSizerFlags(1).CenterVertical().Border(wxTOP | wxBOTTOM, FromDIP(16)));

    auto* client_cfg_button = new StartupButton(header_panel, wxID_ANY, "Client Config", StartupButtonVariant::Secondary);
    client_cfg_button->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SERVER));
    client_cfg_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnClientConfig, this);
    header_sizer->Add(client_cfg_button, wxSizerFlags().CenterVertical().Border(wxTOP | wxBOTTOM | wxRIGHT, FromDIP(14)));

    auto* preferences_button = new StartupButton(header_panel, wxID_PREFERENCES, "Preferences", StartupButtonVariant::Secondary);
	preferences_button->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_GEAR));
	preferences_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnPreferences, this);
	header_sizer->Add(preferences_button, wxSizerFlags().CenterVertical().Border(wxALL, FromDIP(14)));

	header_panel->SetSizer(header_sizer);
	root_sizer->Add(header_panel, wxSizerFlags().Expand().Border(wxLEFT | wxTOP | wxRIGHT, FromDIP(10)));

	auto* content_panel = new wxPanel(this, wxID_ANY);
	content_panel->SetBackgroundColour(Theme::Get(Theme::Role::PanelBackground));
	auto* content_sizer = new wxBoxSizer(wxHORIZONTAL);

	auto* actions_card = new StartupCardPanel(content_panel, "Quick Actions");
	actions_card->SetMinSize(wxSize(FromDIP(170), -1));
	auto* new_map_button = new StartupButton(actions_card, wxID_NEW, "New Map", StartupButtonVariant::Primary);
	new_map_button->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_NEW));
	new_map_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnNewMap, this);
	actions_card->GetBodySizer()->Add(new_map_button, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(10)));

	auto* browse_map_button = new StartupButton(actions_card, wxID_OPEN, "Browse Map", StartupButtonVariant::Secondary);
	browse_map_button->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_OPEN));
	browse_map_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnBrowseMap, this);
	actions_card->GetBodySizer()->Add(browse_map_button, wxSizerFlags().Expand());
	content_sizer->Add(actions_card, wxSizerFlags().Expand().Border(wxALL, FromDIP(10)));

	auto* recent_card = new StartupCardPanel(content_panel, "Recent Maps");
	m_recent_list = new StartupListBox(recent_card, ID_RECENT_LIST);
	m_recent_list->Bind(wxEVT_LISTBOX, &WelcomeDialog::OnRecentMapSelected, this);
	m_recent_list->Bind(wxEVT_LISTBOX_DCLICK, &WelcomeDialog::OnRecentMapActivated, this);
	recent_card->GetBodySizer()->Add(m_recent_list, wxSizerFlags(1).Expand());
	content_sizer->Add(recent_card, wxSizerFlags(22).Expand().Border(wxTOP | wxBOTTOM | wxRIGHT, FromDIP(10)));

	auto* map_card = new StartupCardPanel(content_panel, "Selected Map Info");
	m_map_info_panel = new StartupInfoPanel(map_card);
	map_card->GetBodySizer()->Add(m_map_info_panel, wxSizerFlags(1).Expand());
	content_sizer->Add(map_card, wxSizerFlags(20).Expand().Border(wxTOP | wxBOTTOM | wxRIGHT, FromDIP(10)));

	auto* client_card = new StartupCardPanel(content_panel, "Client Information");
	m_client_info_panel = new StartupInfoPanel(client_card);
	client_card->GetBodySizer()->Add(m_client_info_panel, wxSizerFlags(1).Expand());
	content_sizer->Add(client_card, wxSizerFlags(20).Expand().Border(wxTOP | wxBOTTOM | wxRIGHT, FromDIP(10)));

	auto* available_clients_card = new StartupCardPanel(content_panel, "Available Clients");
	m_client_list = new StartupListBox(available_clients_card, ID_CLIENT_LIST);
	m_client_list->Bind(wxEVT_LISTBOX, &WelcomeDialog::OnClientSelected, this);
	available_clients_card->GetBodySizer()->Add(m_client_list, wxSizerFlags(1).Expand());
	content_sizer->Add(available_clients_card, wxSizerFlags(18).Expand().Border(wxTOP | wxBOTTOM | wxRIGHT, FromDIP(10)));

	content_panel->SetSizer(content_sizer);
	root_sizer->Add(content_panel, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, FromDIP(10)));

	auto* footer_panel = new wxPanel(this, wxID_ANY);
	footer_panel->SetBackgroundColour(Theme::Get(Theme::Role::FooterSurface));
	auto* footer_root_sizer = new wxBoxSizer(wxVERTICAL);

	auto* footer_actions = new wxBoxSizer(wxHORIZONTAL);
	auto* footer_left = new wxBoxSizer(wxHORIZONTAL);
	auto* exit_button = new StartupButton(footer_panel, wxID_EXIT, "Exit", StartupButtonVariant::Secondary);
	exit_button->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_POWER_OFF));
	exit_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnExit, this);
	footer_left->Add(exit_button, wxSizerFlags().CenterVertical().Border(wxALL, FromDIP(10)));
	footer_actions->Add(footer_left, wxSizerFlags(1).CenterVertical());

	m_status_card = new StartupCardPanel(footer_panel, "", true);
	m_status_card->SetMinSize(wxSize(FromDIP(420), -1));
	m_status_text = new wxStaticText(m_status_card, wxID_ANY, "");
	m_status_text->SetFont(Theme::GetFont(9, false));
	m_status_text->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
	m_status_text->SetBackgroundColour(m_status_card->GetBackgroundColour());
	m_status_card->GetBodySizer()->Add(m_status_text, wxSizerFlags(1).Expand());
	footer_actions->Add(m_status_card, wxSizerFlags(2).Expand().Border(wxTOP | wxBOTTOM, FromDIP(10)));

	auto* footer_right = new wxBoxSizer(wxHORIZONTAL);
	footer_right->AddStretchSpacer();

	m_force_load_checkbox = new wxCheckBox(footer_panel, ID_FORCE_LOAD, "Force Load");
	m_force_load_checkbox->SetForegroundColour(Theme::Get(Theme::Role::Text));
	m_force_load_checkbox->SetBackgroundColour(footer_panel->GetBackgroundColour());
	m_force_load_checkbox->Bind(wxEVT_CHECKBOX, &WelcomeDialog::OnForceLoadChanged, this);
	footer_right->Add(m_force_load_checkbox, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(12)));

	m_load_button = new StartupButton(footer_panel, ID_LOAD_BUTTON, "Load Map", StartupButtonVariant::Primary);
	m_load_button->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_OPEN));
	m_load_button->Bind(wxEVT_BUTTON, &WelcomeDialog::OnLoadRequested, this);
	footer_right->Add(m_load_button, wxSizerFlags().CenterVertical().Border(wxALL, FromDIP(10)));
	footer_actions->Add(footer_right, wxSizerFlags(1).Expand());

	footer_root_sizer->Add(footer_actions, wxSizerFlags().Expand());
	footer_panel->SetSizer(footer_root_sizer);
	root_sizer->Add(footer_panel, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(10)));

	SetSizer(root_sizer);

	RefreshRecentMapList();
	RefreshClientList();
}

void WelcomeDialog::OnPreferences(wxCommandEvent& WXUNUSED(event))
{
    rme::ui::dialogs::PreferencesDialog dlg(this);
    dlg.ShowModal();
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
	SetSelectedMapIndex(m_recent_list->GetSelection());
}

void WelcomeDialog::OnRecentMapActivated(wxCommandEvent& WXUNUSED(event)) {
	AttemptLoad(true);
}

void WelcomeDialog::OnClientSelected(wxCommandEvent& WXUNUSED(event)) {
	SetSelectedClientIndex(m_client_list->GetSelection(), true);
}

void WelcomeDialog::OnForceLoadChanged(wxCommandEvent& WXUNUSED(event)) {
	RefreshFooterState();
}

void WelcomeDialog::OnSize(wxSizeEvent& event) {
	UpdateStatusWrap();
	event.Skip();
}

void WelcomeDialog::RefreshRecentMapList() {
	std::vector<StartupListItem> items;
	items.reserve(m_recent_maps.size());
	for (const auto& map_entry : m_recent_maps) {
		items.push_back({
			map_entry.path,
			map_entry.modified_label,
			std::string(ICON_FILE),
		});
	}

	m_recent_list->SetItems(std::move(items));
	if (m_selected_map_index != wxNOT_FOUND && m_selected_map_index < static_cast<int>(m_recent_maps.size())) {
		m_recent_list->SetSelection(m_selected_map_index);
	}
}

void WelcomeDialog::RefreshClientList() {
	std::vector<StartupListItem> items;
	items.reserve(m_configured_clients.size());
	for (const auto& client_entry : m_configured_clients) {
		items.push_back({
			client_entry.name,
			FormatStartupClientPath(client_entry.client_path),
			std::string(ICON_HARD_DRIVE),
		});
	}

	m_client_list->SetItems(std::move(items));
	if (m_selected_client_index != wxNOT_FOUND && m_selected_client_index < static_cast<int>(m_configured_clients.size())) {
		m_client_list->SetSelection(m_selected_client_index);
        if (!m_client_list->IsRowVisible(static_cast<size_t>(m_selected_client_index))) {
            m_client_list->ScrollToRow(static_cast<size_t>(m_selected_client_index));
        }
    }
    if (auto* card = m_client_list->GetParent()) {
        card->Layout();
        card->Refresh();
    }
}

void WelcomeDialog::RefreshMapInfoPanel() {
	m_map_info_panel->SetFields(BuildStartupMapFields(GetSelectedMapInfo()));
    if (auto* card = m_map_info_panel->GetParent()) {
        card->Layout();
        card->Refresh();
    }
}

void WelcomeDialog::RefreshClientInfoPanel() {
	m_client_info_panel->SetFields(BuildStartupClientFields(GetSelectedClient()));
    if (auto* card = m_client_info_panel->GetParent()) {
        card->Layout();
        card->Refresh();
    }
    if (auto* content = m_client_info_panel->GetParent() ? m_client_info_panel->GetParent()->GetParent() : nullptr) {
        content->Layout();
    }
    Layout();
}

void WelcomeDialog::RefreshFooterState() {
	const StartupCompatibilityStatus status = GetCompatibilityStatus();
	m_status_text->SetLabelText(BuildCompatibilityMessage());
	m_status_text->SetForegroundColour(StartupStatusColour(status));

	const bool mismatch = status == StartupCompatibilityStatus::ForceRequired || status == StartupCompatibilityStatus::Forced;
	if (!mismatch && m_force_load_checkbox->GetValue()) {
		m_force_load_checkbox->SetValue(false);
	}
	m_force_load_checkbox->Enable(mismatch);

	const bool can_load = status == StartupCompatibilityStatus::Compatible || status == StartupCompatibilityStatus::Forced;
	m_load_button->Enable(can_load);

	Layout();
	UpdateStatusWrap();
	Layout();
}

void WelcomeDialog::UpdateStatusWrap() {
	if (!m_status_text) {
		return;
	}

	const int wrap_width = m_status_card != nullptr ?
		std::max(m_status_card->GetClientSize().GetWidth() - FromDIP(20), FromDIP(220)) :
		std::max(GetClientSize().GetWidth() - FromDIP(320), FromDIP(240));
	m_status_text->Wrap(wrap_width);
}

void WelcomeDialog::SetSelectedMapIndex(int index) {
	if (index < 0 || index >= static_cast<int>(m_recent_maps.size())) {
		m_selected_map_index = wxNOT_FOUND;
		m_recent_list->SetSelection(wxNOT_FOUND);
	} else {
		m_selected_map_index = index;
		m_recent_list->SetSelection(index);
		EnsurePeeked(m_recent_maps[index].path);
	}

	AutoSelectMatchingClient();
	RefreshMapInfoPanel();
	RefreshClientInfoPanel();
	RefreshFooterState();
}

void WelcomeDialog::SetSelectedClientIndex(int index, bool manual_selection) {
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

    m_has_manual_client_selection = manual_selection;
	RefreshClientInfoPanel();
	RefreshFooterState();
}

void WelcomeDialog::AutoSelectMatchingClient() {
	if (m_has_manual_client_selection || m_selected_map_index == wxNOT_FOUND) {
		return;
	}

	const OTBMStartupPeekResult* info = GetSelectedMapInfo();
	if (!info || info->has_error) {
		return;
	}

	auto exact_match = std::ranges::find_if(m_configured_clients, [info](const auto& client_entry) {
		return client_entry.client->getOtbMajor() == info->items_major_version && client_entry.client->getOtbId() == info->items_minor_version;
	});
	if (exact_match == m_configured_clients.end()) {
		exact_match = std::ranges::find_if(m_configured_clients, [info](const auto& client_entry) {
			return client_entry.client->getOtbId() == info->items_minor_version;
		});
	}

	if (exact_match != m_configured_clients.end()) {
		const int new_index = static_cast<int>(std::distance(m_configured_clients.begin(), exact_match));
		if (new_index != m_selected_client_index) {
			m_selected_client_index = new_index;
			m_client_list->SetSelection(new_index);
            if (!m_client_list->IsRowVisible(static_cast<size_t>(new_index))) {
                m_client_list->ScrollToRow(static_cast<size_t>(new_index));
            }
        }
    } else if (m_selected_client_index == wxNOT_FOUND && !m_configured_clients.empty()) {
		m_selected_client_index = 0;
		m_client_list->SetSelection(0);
	}
}

bool WelcomeDialog::AttemptLoad(bool show_message) {
	if (m_selected_map_index == wxNOT_FOUND) {
		if (show_message) {
			DialogUtil::PopupDialog(this, "Load Map", "Select a map before loading.", wxOK | wxICON_INFORMATION);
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
			const wxString error_message = (map_info != nullptr && !map_info->error_message.empty()) ? map_info->error_message : wxString("The selected map could not be read.");
			DialogUtil::PopupDialog(this, "Load Map", error_message, wxOK | wxICON_WARNING);
		}
		return false;
	}

	const StartupCompatibilityStatus status = GetCompatibilityStatus();
	if (status == StartupCompatibilityStatus::ForceRequired) {
		if (show_message) {
			DialogUtil::PopupDialog(this, "Client Mismatch", "The selected client does not match the map items version. Enable Force Load to continue.", wxOK | wxICON_WARNING);
		}
		return false;
	}

	m_pending_load_request = StartupLoadRequest {
		m_recent_maps[m_selected_map_index].path,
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
		SetSelectedMapIndex(existing_index);
		return true;
	}

	std::erase_if(m_recent_maps, [](const auto& map_entry) {
		return map_entry.ephemeral;
	});

	m_recent_maps.insert(m_recent_maps.begin(), StartupRecentMapEntry {
		path,
		FormatModifiedLabel(path),
		true,
	});
	RefreshRecentMapList();
	SetSelectedMapIndex(0);
	return true;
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

	const auto key = NormalizePathKey(m_recent_maps[m_selected_map_index].path);
	const auto it = m_peek_cache.find(key);
	return it != m_peek_cache.end() ? &it->second : nullptr;
}

ClientVersion* WelcomeDialog::GetSelectedClient() const {
	if (m_selected_client_index == wxNOT_FOUND || m_selected_client_index >= static_cast<int>(m_configured_clients.size())) {
		return nullptr;
	}
	return m_configured_clients[m_selected_client_index].client;
}

StartupCompatibilityStatus WelcomeDialog::GetCompatibilityStatus() const {
	const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
	ClientVersion* client = GetSelectedClient();

	if (!map_info || !client) {
		return StartupCompatibilityStatus::MissingSelection;
	}
	if (map_info->has_error) {
		return StartupCompatibilityStatus::MapError;
	}

	const bool matches = client->getOtbMajor() == map_info->items_major_version && client->getOtbId() == map_info->items_minor_version;
	if (matches) {
		return StartupCompatibilityStatus::Compatible;
	}
	return m_force_load_checkbox->GetValue() ? StartupCompatibilityStatus::Forced : StartupCompatibilityStatus::ForceRequired;
}

wxString WelcomeDialog::BuildCompatibilityMessage() const {
	const OTBMStartupPeekResult* map_info = GetSelectedMapInfo();
	ClientVersion* client = GetSelectedClient();

	if (m_recent_maps.empty()) {
		return "No recent maps yet. Browse for a map or start a new one.";
	}
	if (!map_info) {
		return "Select a map to preview its header information.";
	}
	if (map_info->has_error) {
		return "The selected map could not be previewed. Loading is disabled until a valid OTBM is selected.";
	}
	if (!client) {
		return "Select a configured client to compare against the map header.";
	}

	switch (GetCompatibilityStatus()) {
		case StartupCompatibilityStatus::Compatible:
			return "Selected client matches the map items version. Load is ready.";
		case StartupCompatibilityStatus::Forced:
			return "Client mismatch is being ignored. The map will load with the selected client assets.";
		case StartupCompatibilityStatus::ForceRequired:
			return wxstr(std::format(
				"Map header expects items {}.{} while the selected client provides {}.{}. Enable Force Load to continue anyway.",
				map_info->items_major_version,
				map_info->items_minor_version,
				client->getOtbMajor(),
				client->getOtbId()
			));
		case StartupCompatibilityStatus::MapError:
			return "The selected map could not be previewed. Loading is disabled until a valid OTBM is selected.";
		case StartupCompatibilityStatus::MissingSelection:
		default:
			return "Select both a map and a configured client to continue.";
	}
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

wxString WelcomeDialog::FormatModifiedLabel(const wxString& path) {
	wxFileName filename(path);
	wxDateTime modified_time;
	return filename.GetTimes(nullptr, &modified_time, nullptr) ? modified_time.Format("%Y-%m-%d %H:%M") : wxString("Modified time unavailable");
}

std::string WelcomeDialog::NormalizePathKey(const wxString& path) {
	wxFileName filename(path);
	filename.Normalize(wxPATH_NORM_ABSOLUTE | wxPATH_NORM_DOTS | wxPATH_NORM_TILDE);
	return nstr(filename.GetFullPath());
}
