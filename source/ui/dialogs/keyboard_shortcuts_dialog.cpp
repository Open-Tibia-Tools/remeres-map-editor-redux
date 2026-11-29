// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "ui/dialogs/keyboard_shortcuts_dialog.h"

#include "ui/dialog_util.h"
#include "ui/theme.h"
#include "util/common.h"

#include <algorithm>
#include <cctype>
#include <format>

#include <wx/accel.h>
#include <wx/button.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

namespace {

	using rme::ui::shortcuts::CommandShortcut;
	using rme::ui::shortcuts::EffectiveShortcut;
	using rme::ui::shortcuts::FindConflicts;
	using rme::ui::shortcuts::SetShortcut;

	enum Column {
		COLUMN_COMMAND,
		COLUMN_SHORTCUT,
		COLUMN_DEFAULT,
	};

	bool isModifierOnly(int key_code) {
		return key_code == WXK_SHIFT || key_code == WXK_ALT || key_code == WXK_CONTROL || key_code == WXK_RAW_CONTROL
			|| key_code == WXK_WINDOWS_LEFT || key_code == WXK_WINDOWS_RIGHT || key_code == WXK_WINDOWS_MENU || key_code == WXK_CAPITAL
			|| key_code == WXK_NUMLOCK || key_code == WXK_SCROLL || key_code == WXK_NONE;
	}

	// The key combination as a menu label writes it ("Ctrl+Shift+K"); empty for a modifier alone.
	std::string shortcutFromKey(const wxKeyEvent& event) {
		const int key_code = event.GetKeyCode();
		if (isModifierOnly(key_code)) {
			return {};
		}
		int flags = wxACCEL_NORMAL;
		if (event.ControlDown()) {
			flags |= wxACCEL_CTRL;
		}
		if (event.AltDown()) {
			flags |= wxACCEL_ALT;
		}
		if (event.ShiftDown()) {
			flags |= wxACCEL_SHIFT;
		}
		return wxAcceleratorEntry(flags, key_code).ToString().ToStdString(wxConvUTF8);
	}

	bool containsNoCase(const std::string& text, const std::string& needle) {
		const auto lower = [](std::string value) {
			std::ranges::transform(value, value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return value;
		};
		return lower(text).find(lower(needle)) != std::string::npos;
	}

} // namespace

KeyboardShortcutsDialog::KeyboardShortcutsDialog(wxWindow* parent, std::vector<MenuBar::ShortcutEntry> entries, rme::ui::shortcuts::ShortcutOverrides overrides) :
	wxDialog(parent, wxID_ANY, "Keyboard Shortcuts", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
	entries_(std::move(entries)),
	overrides_(std::move(overrides)) {
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	filter_ = new wxTextCtrl(this, wxID_ANY);
	filter_->SetHint("Search commands or shortcuts");
	sizer->Add(filter_, wxSizerFlags().Expand().Border(wxALL, FromDIP(8)));

	list_ = new wxListView(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(620, 380)), wxLC_REPORT | wxLC_SINGLE_SEL);
	list_->AppendColumn("Command", wxLIST_FORMAT_LEFT, FromDIP(340));
	list_->AppendColumn("Shortcut", wxLIST_FORMAT_LEFT, FromDIP(130));
	list_->AppendColumn("Default", wxLIST_FORMAT_LEFT, FromDIP(130));
	sizer->Add(list_, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, FromDIP(8)));

	auto* editSizer = new wxBoxSizer(wxHORIZONTAL);
	editSizer->Add(new wxStaticText(this, wxID_ANY, "Shortcut:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(6)));
	capture_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
	capture_->SetHint("Click here and press the new key combination (Esc leaves the field)");
	editSizer->Add(capture_, wxSizerFlags(1).CenterVertical());
	clear_button_ = new wxButton(this, wxID_ANY, "Clear");
	clear_button_->SetToolTip("Remove the shortcut from this command.");
	editSizer->Add(clear_button_, wxSizerFlags().CenterVertical().Border(wxLEFT, FromDIP(6)));
	reset_button_ = new wxButton(this, wxID_ANY, "Reset");
	reset_button_->SetToolTip("Give this command its default shortcut again.");
	editSizer->Add(reset_button_, wxSizerFlags().CenterVertical().Border(wxLEFT, FromDIP(6)));
	sizer->Add(editSizer, wxSizerFlags().Expand().Border(wxALL, FromDIP(8)));

	status_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
	status_->SetForegroundColour(Theme::Get(Theme::Role::Error));
	sizer->Add(status_, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, FromDIP(8)));

	auto* note = new wxStaticText(this, wxID_ANY, "Keys handled directly on the map (arrows, Tab, number keys) are not listed here.");
	note->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
	sizer->Add(note, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxTOP, FromDIP(8)));

	auto* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
	auto* resetAllButton = new wxButton(this, wxID_ANY, "Reset All");
	resetAllButton->SetToolTip("Give every command its default shortcut again.");
	buttonSizer->Add(resetAllButton);
	buttonSizer->AddStretchSpacer(1);
	auto* okButton = new wxButton(this, wxID_OK, "OK");
	buttonSizer->Add(okButton, wxSizerFlags().Border(wxRIGHT, FromDIP(6)));
	buttonSizer->Add(new wxButton(this, wxID_CANCEL, "Cancel"));
	sizer->Add(buttonSizer, wxSizerFlags().Expand().Border(wxALL, FromDIP(8)));

	SetSizerAndFit(sizer);
	SetMinSize(GetSize());
	Centre(wxBOTH);

	filter_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { RebuildList(); });
	list_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent&) { RefreshSelection(); });
	list_->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent&) { RefreshSelection(); });
	clear_button_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetSelectedShortcut(std::string()); });
	reset_button_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (const MenuBar::ShortcutEntry* entry = SelectedEntry()) {
			SetSelectedShortcut(entry->default_shortcut);
		}
	});
	resetAllButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		overrides_.clear();
		UpdateConflicts();
		RefreshRows();
		RefreshSelection();
	});
	okButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnOk(); });
	// Char hook: the capture field must also get Tab, Enter and Escape.
	Bind(wxEVT_CHAR_HOOK, &KeyboardShortcutsDialog::OnCharHook, this);

	UpdateConflicts();
	RebuildList();
}

std::string KeyboardShortcutsDialog::ShortcutOf(const MenuBar::ShortcutEntry& entry) const {
	return EffectiveShortcut(overrides_, entry.action, entry.default_shortcut);
}

const MenuBar::ShortcutEntry* KeyboardShortcutsDialog::SelectedEntry() const {
	const long row = list_->GetFirstSelected();
	if (row < 0 || static_cast<size_t>(row) >= rows_.size()) {
		return nullptr;
	}
	return &entries_[rows_[static_cast<size_t>(row)]];
}

void KeyboardShortcutsDialog::RebuildList() {
	const std::string needle = filter_->GetValue().ToStdString(wxConvUTF8);
	const MenuBar::ShortcutEntry* selected = SelectedEntry();
	const std::string selected_action = selected ? selected->action : std::string();

	rows_.clear();
	for (size_t i = 0; i < entries_.size(); ++i) {
		const MenuBar::ShortcutEntry& entry = entries_[i];
		if (needle.empty() || containsNoCase(entry.menu_path, needle) || containsNoCase(ShortcutOf(entry), needle)) {
			rows_.push_back(i);
		}
	}

	list_->Freeze();
	list_->DeleteAllItems();
	for (size_t row = 0; row < rows_.size(); ++row) {
		list_->InsertItem(static_cast<long>(row), wxstr(entries_[rows_[row]].menu_path));
	}
	RefreshRows();
	for (size_t row = 0; row < rows_.size(); ++row) {
		if (entries_[rows_[row]].action == selected_action) {
			list_->Select(static_cast<long>(row));
			list_->EnsureVisible(static_cast<long>(row));
		}
	}
	list_->Thaw();
	RefreshSelection();
}

void KeyboardShortcutsDialog::RefreshRows() {
	const wxColour normal = list_->GetTextColour();
	const wxColour conflict = Theme::Get(Theme::Role::Error);
	for (size_t row = 0; row < rows_.size(); ++row) {
		const MenuBar::ShortcutEntry& entry = entries_[rows_[row]];
		const long item = static_cast<long>(row);
		list_->SetItem(item, COLUMN_SHORTCUT, wxstr(ShortcutOf(entry)));
		list_->SetItem(item, COLUMN_DEFAULT, wxstr(entry.default_shortcut));
		list_->SetItemTextColour(item, conflicts_.contains(entry.action) ? conflict : normal);
	}
}

void KeyboardShortcutsDialog::RefreshSelection() {
	const MenuBar::ShortcutEntry* entry = SelectedEntry();
	capture_->Enable(entry != nullptr);
	clear_button_->Enable(entry != nullptr && !ShortcutOf(*entry).empty());
	reset_button_->Enable(entry != nullptr && ShortcutOf(*entry) != entry->default_shortcut);
	capture_->ChangeValue(entry ? wxstr(ShortcutOf(*entry)) : wxString());

	wxString status;
	if (entry) {
		if (const auto it = conflicts_.find(entry->action); it != conflicts_.end()) {
			status = "Also used by: ";
			for (size_t i = 0; i < it->second.size(); ++i) {
				status += (i == 0 ? "" : ", ") + wxstr(it->second[i]);
			}
		}
	} else if (!conflicts_.empty()) {
		status = wxstr(std::format("{} commands share a shortcut with another command (shown in red).", conflicts_.size()));
	}
	status_->SetLabelText(status);
	Layout();
}

void KeyboardShortcutsDialog::UpdateConflicts() {
	std::vector<CommandShortcut> commands;
	commands.reserve(entries_.size());
	for (const MenuBar::ShortcutEntry& entry : entries_) {
		commands.push_back(CommandShortcut { .action = entry.action, .shortcut = ShortcutOf(entry) });
	}

	conflicts_.clear();
	for (const std::vector<std::string>& group : FindConflicts(commands)) {
		for (const std::string& action : group) {
			std::vector<std::string>& others = conflicts_[action];
			for (const std::string& other : group) {
				if (other == action) {
					continue;
				}
				const auto entry = std::ranges::find(entries_, other, &MenuBar::ShortcutEntry::action);
				others.push_back(entry != entries_.end() ? entry->menu_path : other);
			}
		}
	}
}

void KeyboardShortcutsDialog::SetSelectedShortcut(const std::string& shortcut) {
	const MenuBar::ShortcutEntry* entry = SelectedEntry();
	if (!entry) {
		return;
	}
	SetShortcut(overrides_, entry->action, shortcut, entry->default_shortcut);
	UpdateConflicts();
	RefreshRows();
	RefreshSelection();
}

void KeyboardShortcutsDialog::OnCharHook(wxKeyEvent& event) {
	if (FindFocus() != capture_ || !SelectedEntry()) {
		event.Skip();
		return;
	}
	if (event.GetKeyCode() == WXK_ESCAPE && !event.HasAnyModifiers()) {
		// Leaves the field without a change; Esc alone is not taken as a shortcut.
		list_->SetFocus();
		return;
	}
	const std::string shortcut = shortcutFromKey(event);
	if (!shortcut.empty() && MainMenuBar::IsValidShortcut(shortcut)) {
		SetSelectedShortcut(shortcut);
	}
	// Not skipped: the key is the shortcut, not a dialog command.
}

void KeyboardShortcutsDialog::OnOk() {
	if (!conflicts_.empty()) {
		const long answer = DialogUtil::PopupDialog(
			this, "Keyboard Shortcuts",
			wxstr(std::format("{} commands share a shortcut with another command; only one of them runs when the keys are pressed.\n\nSave anyway?", conflicts_.size())),
			wxYES_NO | wxICON_WARNING
		);
		if (answer != wxID_YES) {
			return;
		}
	}
	EndModal(wxID_OK);
}
