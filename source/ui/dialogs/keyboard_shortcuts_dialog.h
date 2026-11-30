// SPDX-License-Identifier: MIT
#ifndef RME_UI_DIALOGS_KEYBOARD_SHORTCUTS_DIALOG_H_
#define RME_UI_DIALOGS_KEYBOARD_SHORTCUTS_DIALOG_H_

#include "ui/menubar/shortcut_map.h"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <wx/dialog.h>

class wxButton;
class wxKeyEvent;
class wxListView;
class wxStaticText;
class wxTextCtrl;

/// File > Keyboard Shortcuts...: lists every menu command with its shortcut and
/// lets the user press a new key combination for it, clear it or reset it.
/// Works on a copy; the caller saves GetOverrides() after OK.
class KeyboardShortcutsDialog : public wxDialog {
public:
	KeyboardShortcutsDialog(wxWindow* parent, std::vector<rme::ui::shortcuts::ShortcutCommand> entries, rme::ui::shortcuts::ShortcutOverrides overrides);

	[[nodiscard]] const rme::ui::shortcuts::ShortcutOverrides& GetOverrides() const {
		return overrides_;
	}

private:
	[[nodiscard]] std::string ShortcutOf(const rme::ui::shortcuts::ShortcutCommand& entry) const;
	[[nodiscard]] const rme::ui::shortcuts::ShortcutCommand* SelectedEntry() const;

	// keep_action stays listed even when it no longer matches the filter.
	void RebuildList(const std::optional<std::string>& keep_action);
	void RefreshRows();
	void RefreshSelection();
	void UpdateConflicts();

	void SetSelectedShortcut(const std::string& shortcut);
	void OnCharHook(wxKeyEvent& event);
	void OnOk();

	std::vector<rme::ui::shortcuts::ShortcutCommand> entries_;
	const rme::ui::shortcuts::ShortcutOverrides initial_overrides_;
	rme::ui::shortcuts::ShortcutOverrides overrides_;
	// action -> menu paths of the other commands on the same key combination
	std::map<std::string, std::vector<std::string>> conflicts_;
	// row -> index in entries_
	std::vector<std::size_t> rows_;

	wxTextCtrl* filter_ = nullptr;
	wxListView* list_ = nullptr;
	wxTextCtrl* capture_ = nullptr;
	wxButton* clear_button_ = nullptr;
	wxButton* reset_button_ = nullptr;
	wxStaticText* status_ = nullptr;
};

#endif
