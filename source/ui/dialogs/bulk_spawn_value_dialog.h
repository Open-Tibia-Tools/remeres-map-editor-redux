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

#ifndef RME_UI_DIALOGS_BULK_SPAWN_VALUE_DIALOG_H_
#define RME_UI_DIALOGS_BULK_SPAWN_VALUE_DIALOG_H_

#include <wx/dialog.h>
#include <wx/string.h>

class wxCommandEvent;
class wxSpinCtrl;
class wxWindow;

struct BulkSpawnValueDialogOptions {
	wxString title;
	wxString summary;
	wxString field_label;
	int min_value = 1;
	int max_value = 100;
	int initial_value = 1;
	bool values_differ = false;
};

class BulkSpawnValueDialog : public wxDialog {
public:
	BulkSpawnValueDialog(wxWindow* parent, const BulkSpawnValueDialogOptions& options);
	~BulkSpawnValueDialog() override = default;

	[[nodiscard]] int GetValue() const;

private:
	void OnClickOK(wxCommandEvent& event);
	void OnClickCancel(wxCommandEvent& event);

	wxSpinCtrl* spin_value_ = nullptr;
	int min_value_ = 1;
	int max_value_ = 100;
};

#endif // RME_UI_DIALOGS_BULK_SPAWN_VALUE_DIALOG_H_
