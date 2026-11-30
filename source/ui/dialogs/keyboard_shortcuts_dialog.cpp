// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "ui/dialogs/keyboard_shortcuts_dialog.h"

#include "ui/dialog_util.h"
#include "ui/main_menubar.h"
#include "ui/theme.h"
#include "util/common.h"

#include <algorithm>
#include <format>
#include <optional>
#include <string_view>

#include <wx/accel.h>
#include <wx/button.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

namespace {

	using rme::ui::shortcuts::CanonicalShortcut;
	using rme::ui::shortcuts::CaptureKeyAction;
	using rme::ui::shortcuts::CapturedKey;
	using rme::ui::shortcuts::CommandShortcut;
	using rme::ui::shortcuts::DecideCaptureKey;
	using rme::ui::shortcuts::DiffOverrides;
	using rme::ui::shortcuts::EffectiveShortcut;
	using rme::ui::shortcuts::FindConflicts;
	using rme::ui::shortcuts::FindMapKeyClashes;
	using rme::ui::shortcuts::ListedCommand;
	using rme::ui::shortcuts::MapKeyUse;
	using rme::ui::shortcuts::ResetToDefaults;
	using rme::ui::shortcuts::SetShortcut;
	using rme::ui::shortcuts::ShortcutCommand;
	using rme::ui::shortcuts::VisibleCommands;

	enum class Column : long {
		Command,
		Shortcut,
		Default,
	};

	bool isModifierOnly(int key_code) {
		return key_code == WXK_SHIFT || key_code == WXK_ALT || key_code == WXK_CONTROL || key_code == WXK_RAW_CONTROL
			|| key_code == WXK_WINDOWS_LEFT || key_code == WXK_WINDOWS_RIGHT || key_code == WXK_WINDOWS_MENU || key_code == WXK_CAPITAL
			|| key_code == WXK_NUMLOCK || key_code == WXK_SCROLL || key_code == WXK_NONE;
	}

	CapturedKey capturedKey(const wxKeyEvent& event) {
		const int key_code = event.GetKeyCode();
		return CapturedKey {
			.is_escape = key_code == WXK_ESCAPE,
			.is_tab = key_code == WXK_TAB,
			.is_modifier = isModifierOnly(key_code),
			.has_name = !rme::ui::shortcuts::IsUnnamedKeyCode(key_code, WXK_START),
			.ctrl = event.ControlDown(),
			.alt = event.AltDown(),
			.shift = event.ShiftDown(),
		};
	}

	// The key combination as a menu label writes it ("Ctrl+Shift+K"), for a key DecideCaptureKey captures.
	std::string shortcutFromKey(const wxKeyEvent& event) {
		const int key_code = event.GetKeyCode();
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
		// Untranslated modifier names: the text is saved to config.toml and compared by CanonicalShortcut.
		return wxAcceleratorEntry(flags, key_code).ToRawString().ToStdString(wxConvUTF8);
	}

} // namespace

KeyboardShortcutsDialog::KeyboardShortcutsDialog(wxWindow* parent, std::vector<ShortcutCommand> entries, rme::ui::shortcuts::ShortcutOverrides overrides) :
	wxDialog(parent, wxID_ANY, "Keyboard Shortcuts", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
	entries_(std::move(entries)),
	initial_overrides_(overrides),
	overrides_(std::move(overrides)) {
	const int margin = Theme::Grid(2);
	const int gap = Theme::Grid(1);
	auto* sizer = new wxBoxSizer(wxVERTICAL);

	filter_ = new wxTextCtrl(this, wxID_ANY);
	filter_->SetHint("Search commands or shortcuts");
	sizer->Add(filter_, wxSizerFlags().Expand().Border(wxALL, margin));

	list_ = new wxListView(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(620, 380)), wxLC_REPORT | wxLC_SINGLE_SEL);
	list_->AppendColumn("Command", wxLIST_FORMAT_LEFT, FromDIP(340));
	list_->AppendColumn("Shortcut", wxLIST_FORMAT_LEFT, FromDIP(130));
	list_->AppendColumn("Default", wxLIST_FORMAT_LEFT, FromDIP(130));
	sizer->Add(list_, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, margin));

	auto* editSizer = new wxBoxSizer(wxHORIZONTAL);
	editSizer->Add(new wxStaticText(this, wxID_ANY, "Shortcut:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, gap));
	capture_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
	capture_->SetHint("Click here and press the new key combination (Tab or Esc leaves the field)");
	editSizer->Add(capture_, wxSizerFlags(1).CenterVertical());
	clear_button_ = new wxButton(this, wxID_ANY, "Clear");
	editSizer->Add(clear_button_, wxSizerFlags().CenterVertical().Border(wxLEFT, gap));
	reset_button_ = new wxButton(this, wxID_ANY, "Reset");
	editSizer->Add(reset_button_, wxSizerFlags().CenterVertical().Border(wxLEFT, gap));
	sizer->Add(editSizer, wxSizerFlags().Expand().Border(wxALL, margin));

	status_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
	status_->SetForegroundColour(Theme::Get(Theme::Role::Error));
	sizer->Add(status_, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, margin));

	auto* note = new wxStaticText(this, wxID_ANY, "Keys handled directly on the map (arrows, Tab, number keys) are not listed here; a menu shortcut on one of them takes it from the map.");
	note->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
	sizer->Add(note, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxTOP, margin));

	auto* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
	auto* resetAllButton = new wxButton(this, wxID_ANY, "Reset All");
	buttonSizer->Add(resetAllButton);
	buttonSizer->AddStretchSpacer(1);
	auto* okButton = new wxButton(this, wxID_OK, "OK");
	buttonSizer->Add(okButton, wxSizerFlags().Border(wxRIGHT, gap));
	buttonSizer->Add(new wxButton(this, wxID_CANCEL, "Cancel"));
	sizer->Add(buttonSizer, wxSizerFlags().Expand().Border(wxALL, margin));

	SetSizerAndFit(sizer);
	SetMinSize(GetSize());
	Centre(wxBOTH);

	filter_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { RebuildList(std::nullopt); });
	list_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent&) { RefreshSelection(); });
	list_->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent&) { RefreshSelection(); });
	clear_button_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetSelectedShortcut(std::string()); });
	reset_button_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (const ShortcutCommand* entry = SelectedEntry()) {
			SetSelectedShortcut(entry->default_shortcut);
		}
	});
	resetAllButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		const ShortcutCommand* selected = SelectedEntry();
		const std::optional<std::string> keep = selected ? std::optional<std::string>(selected->action) : std::nullopt;
		std::vector<std::string> actions;
		actions.reserve(entries_.size());
		for (const ShortcutCommand& entry : entries_) {
			actions.push_back(entry.action);
		}
		ResetToDefaults(overrides_, actions);
		UpdateConflicts();
		RebuildList(keep);
	});
	okButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnOk(); });
	// Char hook: the capture field must also get Tab, Enter and Escape.
	Bind(wxEVT_CHAR_HOOK, &KeyboardShortcutsDialog::OnCharHook, this);

	UpdateConflicts();
	RebuildList(std::nullopt);
}

std::string KeyboardShortcutsDialog::ShortcutOf(const ShortcutCommand& entry) const {
	return EffectiveShortcut(overrides_, entry.action, entry.default_shortcut);
}

const ShortcutCommand* KeyboardShortcutsDialog::SelectedEntry() const {
	const long row = list_->GetFirstSelected();
	if (row < 0 || static_cast<size_t>(row) >= rows_.size()) {
		return nullptr;
	}
	return &entries_[rows_[static_cast<size_t>(row)]];
}

void KeyboardShortcutsDialog::RebuildList(const std::optional<std::string>& keep_action) {
	const std::string needle = filter_->GetValue().ToStdString(wxConvUTF8);
	const ShortcutCommand* selected = SelectedEntry();
	const std::string selected_action = selected ? selected->action : std::string();

	std::vector<ListedCommand> commands;
	commands.reserve(entries_.size());
	for (const ShortcutCommand& entry : entries_) {
		commands.push_back(ListedCommand { .action = entry.action, .menu_path = entry.menu_path, .shortcut = ShortcutOf(entry) });
	}
	std::vector<size_t> rows = VisibleCommands(commands, needle, keep_action ? std::optional<std::string_view>(*keep_action) : std::nullopt);
	if (rows == rows_ && list_->GetItemCount() == static_cast<int>(rows_.size())) {
		// Same rows: update the cells in place and keep the selection and focus as they are.
		RefreshRows();
		RefreshSelection();
		return;
	}
	rows_ = std::move(rows);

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
		const ShortcutCommand& entry = entries_[rows_[row]];
		const long item = static_cast<long>(row);
		list_->SetItem(item, static_cast<long>(Column::Shortcut), wxstr(ShortcutOf(entry)));
		list_->SetItem(item, static_cast<long>(Column::Default), wxstr(entry.default_shortcut));
		list_->SetItemTextColour(item, conflicts_.contains(entry.action) ? conflict : normal);
	}
}

void KeyboardShortcutsDialog::RefreshSelection() {
	const ShortcutCommand* entry = SelectedEntry();
	capture_->Enable(entry != nullptr);
	clear_button_->Enable(entry != nullptr && !ShortcutOf(*entry).empty());
	reset_button_->Enable(entry != nullptr && CanonicalShortcut(ShortcutOf(*entry)) != CanonicalShortcut(entry->default_shortcut));
	capture_->ChangeValue(entry ? wxstr(ShortcutOf(*entry)) : wxString());

	wxString status;
	if (entry) {
		if (const auto it = conflicts_.find(entry->action); it != conflicts_.end()) {
			status = "Also used by: ";
			for (size_t i = 0; i < it->second.size(); ++i) {
				status += (i == 0 ? "" : ", ") + wxstr(it->second[i]);
			}
		}
		if (const auto use = MapKeyUse(ShortcutOf(*entry))) {
			status += wxstr(std::format("{}On the map this key {}; the menu command takes it.", status.empty() ? "" : "\n", *use));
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
	for (const ShortcutCommand& entry : entries_) {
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
				const auto entry = std::ranges::find(entries_, other, &ShortcutCommand::action);
				others.push_back(entry != entries_.end() ? entry->menu_path : other);
			}
		}
	}
}

void KeyboardShortcutsDialog::SetSelectedShortcut(const std::string& shortcut) {
	const ShortcutCommand* entry = SelectedEntry();
	if (!entry) {
		return;
	}
	const std::string action = entry->action;
	SetShortcut(overrides_, action, shortcut, entry->default_shortcut);
	UpdateConflicts();
	// The filter may match other rows now; the edited command stays listed so it can still be edited.
	RebuildList(action);
}

void KeyboardShortcutsDialog::OnCharHook(wxKeyEvent& event) {
	if (FindFocus() != capture_ || !SelectedEntry()) {
		event.Skip();
		return;
	}
	switch (DecideCaptureKey(capturedKey(event))) {
		case CaptureKeyAction::LeaveField:
			// Leaves the field without a change; Esc alone is not taken as a shortcut.
			list_->SetFocus();
			return;
		case CaptureKeyAction::PassOn:
			event.Skip();
			return;
		case CaptureKeyAction::Ignore:
			return;
		case CaptureKeyAction::Capture:
			break;
	}
	const std::string shortcut = shortcutFromKey(event);
	if (!shortcut.empty() && MainMenuBar::IsValidShortcut(shortcut)) {
		SetSelectedShortcut(shortcut);
	}
	// Not skipped: the key is the shortcut, not a dialog command.
}

void KeyboardShortcutsDialog::OnOk() {
	std::string problems;
	if (!conflicts_.empty()) {
		problems += std::format("{} commands share a shortcut with another command; only one of them runs when the keys are pressed.\n\n", conflicts_.size());
	}
	// Every shared shortcut is reported, also one saved before: only one of the commands runs.
	// Map-key clashes are asked about only for shortcuts changed in this dialog; the ones saved
	// before were accepted then.
	const auto clashes = FindMapKeyClashes(DiffOverrides(initial_overrides_, overrides_));
	if (!clashes.empty()) {
		problems += "These shortcuts take a key from the map:\n";
		for (const auto& clash : clashes) {
			const auto entry = std::ranges::find(entries_, clash.action, &ShortcutCommand::action);
			problems += std::format("- {} ({}): on the map this key {}.\n", entry != entries_.end() ? entry->menu_path : clash.action, clash.shortcut, clash.map_use);
		}
		problems += "\n";
	}
	if (!problems.empty()) {
		const long answer = DialogUtil::PopupDialog(this, "Keyboard Shortcuts", wxstr(problems + "Save anyway?"), wxYES_NO | wxICON_WARNING);
		if (answer != wxID_YES) {
			return;
		}
	}
	EndModal(wxID_OK);
}
