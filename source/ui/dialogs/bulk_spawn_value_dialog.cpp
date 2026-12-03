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

#include "ui/dialogs/bulk_spawn_value_dialog.h"

#include "ui/theme.h"

#include <wx/spinctrl.h>
#include <algorithm>

BulkSpawnValueDialog::BulkSpawnValueDialog(wxWindow* parent, const BulkSpawnValueDialogOptions& options) :
	wxDialog(parent, wxID_ANY, options.title, wxDefaultPosition, wxDefaultSize, wxCAPTION | wxCLOSE_BOX | wxSYSTEM_MENU),
	min_value_(options.min_value),
	max_value_(std::max(options.min_value, options.max_value))
{
	SetFont(Theme::GetFont());
	SetBackgroundColour(Theme::Get(Theme::Role::Surface));
	SetForegroundColour(Theme::Get(Theme::Role::Text));

	wxBoxSizer* root_sizer = new wxBoxSizer(wxVERTICAL);
	const int outer_pad = Theme::Grid(4);
	const int row_gap = Theme::Grid(2);

	wxStaticText* summary_label = new wxStaticText(this, wxID_ANY, options.summary);
	summary_label->SetForegroundColour(Theme::Get(Theme::Role::Text));
	root_sizer->Add(summary_label, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, outer_pad);

	if (options.values_differ) {
		wxStaticText* mixed_label = new wxStaticText(this, wxID_ANY, "Selected items currently have mixed values.");
		mixed_label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
		root_sizer->Add(mixed_label, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, outer_pad);
	}

	wxBoxSizer* input_row = new wxBoxSizer(wxHORIZONTAL);
	wxStaticText* field_text = new wxStaticText(this, wxID_ANY, options.field_label);
	field_text->SetForegroundColour(Theme::Get(Theme::Role::Text));
	input_row->Add(field_text, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, Theme::Grid(3));

	const int clamped_initial = std::clamp(options.initial_value, min_value_, max_value_);
	spin_value_ = new wxSpinCtrl(
		this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(110), -1), wxSP_ARROW_KEYS | wxTE_PROCESS_ENTER, min_value_,
		max_value_, clamped_initial
	);
	spin_value_->SetBackgroundColour(Theme::Get(Theme::Role::Background));
	spin_value_->SetForegroundColour(Theme::Get(Theme::Role::Text));
	input_row->Add(spin_value_, 1, wxALIGN_CENTER_VERTICAL);

	root_sizer->Add(input_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, outer_pad);

	wxBoxSizer* buttons_sizer = new wxBoxSizer(wxHORIZONTAL);
	wxButton* ok_btn = new wxButton(this, wxID_OK, "Apply");
	ok_btn->SetDefault();
	wxButton* cancel_btn = new wxButton(this, wxID_CANCEL, "Cancel");
	buttons_sizer->AddStretchSpacer(1);
	buttons_sizer->Add(ok_btn, 0, wxRIGHT, row_gap);
	buttons_sizer->Add(cancel_btn, 0);

	root_sizer->Add(buttons_sizer, 0, wxEXPAND | wxALL, outer_pad);

	SetSizerAndFit(root_sizer);
	Centre(wxBOTH);

	if (spin_value_) {
		spin_value_->SetFocus();
		spin_value_->SetSelection(0, -1);
	}

	ok_btn->Bind(wxEVT_BUTTON, &BulkSpawnValueDialog::OnClickOK, this);
	cancel_btn->Bind(wxEVT_BUTTON, &BulkSpawnValueDialog::OnClickCancel, this);
	spin_value_->Bind(wxEVT_TEXT_ENTER, &BulkSpawnValueDialog::OnClickOK, this);
}

int BulkSpawnValueDialog::GetValue() const
{
	if (!spin_value_) {
		return min_value_;
	}
	return std::clamp(spin_value_->GetValue(), min_value_, max_value_);
}

void BulkSpawnValueDialog::OnClickOK(wxCommandEvent& WXUNUSED(event))
{
	EndModal(wxID_OK);
}

void BulkSpawnValueDialog::OnClickCancel(wxCommandEvent& WXUNUSED(event))
{
	EndModal(wxID_CANCEL);
}
