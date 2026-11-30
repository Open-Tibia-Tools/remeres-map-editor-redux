//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/doodad_editor_panel.h"

#include "item_definitions/core/item_definition_store.h"
#include "ui/dialogs/brush_creator/chance_item_list.h"
#include "ui/dialogs/brush_creator/tileset_target_choice.h"
#include "ui/theme.h"
#include "util/common.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

DoodadEditorPanel::DoodadEditorPanel(wxWindow* parent, std::function<void()> on_change_) :
	wxPanel(parent),
	on_change(std::move(on_change_)) {
	auto* box = new wxStaticBoxSizer(wxVERTICAL, this, "Doodad brush");
	wxWindow* host = box->GetStaticBox();
	const int gap = Theme::Grid(1);
	const BrushCreator::DoodadDraft defaults;

	export_doodad = new wxCheckBox(host, wxID_ANY, "Export the doodad brush");
	export_doodad->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); });
	box->Add(export_doodad, wxSizerFlags().Border(wxALL, gap));

	auto* name_row = new wxBoxSizer(wxHORIZONTAL);
	name_row->Add(new wxStaticText(host, wxID_ANY, "Name:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));
	name = new wxTextCtrl(host, wxID_ANY);
	name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Changed(); });
	name_row->Add(name, wxSizerFlags(1));
	box->Add(name_row, wxSizerFlags().Expand().Border(wxALL, gap));

	items = new ChanceItemList(host, [this] { Changed(); });
	box->Add(items, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, gap));

	auto* remove = new wxButton(host, wxID_ANY, "Remove item");
	remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (items->RemoveSelected()) {
			Changed();
		}
	});
	box->Add(remove, wxSizerFlags().Border(wxALL, gap));

	const auto add_option = [&](wxCheckBox*& box_out, const char* label, const char* tooltip, bool value) {
		box_out = new wxCheckBox(host, wxID_ANY, label);
		box_out->SetValue(value);
		box_out->SetToolTip(tooltip);
		box_out->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); });
	};
	add_option(draggable, "Draggable", "The brush can be dragged over an area.", defaults.draggable);
	add_option(on_blocking, "On blocking tiles", "The doodad may be placed on tiles that block movement.", defaults.on_blocking);
	add_option(one_size, "One size", "The brush size is ignored: one doodad per click.", defaults.one_size);
	add_option(redo_borders, "Redo borders", "Borders around the doodad are recalculated after placing it.", defaults.redo_borders);
	auto* options = new wxGridSizer(2, gap, Theme::Grid(2));
	options->Add(draggable);
	options->Add(on_blocking);
	options->Add(one_size);
	options->Add(redo_borders);
	box->Add(options, wxSizerFlags().Expand().Border(wxALL, gap));

	auto* thickness_row = new wxBoxSizer(wxHORIZONTAL);
	thickness_row->Add(new wxStaticText(host, wxID_ANY, "Thickness:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));
	thickness = new wxSpinCtrl(host, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1, BrushCreator::kMaxThickness, defaults.thickness);
	thickness->SetToolTip("How densely a drag places the doodad: the first number out of the second.");
	thickness->Bind(wxEVT_SPINCTRL, [this](wxCommandEvent&) { Changed(); });
	thickness_row->Add(thickness, wxSizerFlags().CenterVertical());
	thickness_row->Add(new wxStaticText(host, wxID_ANY, "/"), wxSizerFlags().CenterVertical().Border(wxLEFT | wxRIGHT, Theme::Grid(1)));
	thickness_ceiling = new wxSpinCtrl(host, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1, BrushCreator::kMaxThickness, defaults.thickness_ceiling);
	thickness_ceiling->Bind(wxEVT_SPINCTRL, [this](wxCommandEvent&) { Changed(); });
	thickness_row->Add(thickness_ceiling, wxSizerFlags().CenterVertical());
	box->Add(thickness_row, wxSizerFlags().Border(wxALL, gap));

	auto* note = new wxStaticText(host, wxID_ANY, "Single items only: composites and alternates are edited in the XML.");
	note->Wrap(Theme::Grid(110));
	box->Add(note, wxSizerFlags().Expand().Border(wxALL, gap));

	tileset = new TilesetTargetChoice(host, BrushCreator::TilesetPalette::Doodad, [this] { Changed(); });
	box->Add(tileset, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
}

void DoodadEditorPanel::AddItem(uint16_t id) {
	if (items->Contains(id)) {
		return;
	}
	items->AppendRow(id, BrushCreator::kDoodadItemChance);
	export_doodad->SetValue(true);
	Changed();
}

void DoodadEditorPanel::SetItems(std::span<const uint16_t> group) {
	items->DeleteAllItems();
	for (const BrushCreator::DoodadItem& item : BrushCreator::SuggestDoodadItems(group)) {
		items->AppendRow(item.id, item.chance.value_or(0));
	}
	if (name->GetValue().IsEmpty() && !group.empty()) {
		if (const auto definition = g_item_definitions.get(group.front()); definition && !definition.name().empty()) {
			name->ChangeValue(wxstr(definition.name()));
		}
	}
	export_doodad->SetValue(true);
	Changed();
}

BrushCreator::DoodadDraft DoodadEditorPanel::Draft() const {
	BrushCreator::DoodadDraft draft;
	draft.name = nstr(name->GetValue().Trim().Trim(false));
	for (const ChanceItemList::Row& row : items->Rows()) {
		draft.items.push_back({ .id = row.id, .chance = BrushCreator::ParseChance(row.chance) });
	}
	draft.draggable = draggable->GetValue();
	draft.on_blocking = on_blocking->GetValue();
	draft.one_size = one_size->GetValue();
	draft.redo_borders = redo_borders->GetValue();
	draft.thickness = thickness->GetValue();
	draft.thickness_ceiling = thickness_ceiling->GetValue();
	return draft;
}

bool DoodadEditorPanel::ExportEnabled() const {
	return export_doodad->GetValue();
}

BrushCreator::TilesetTarget DoodadEditorPanel::Tileset() const {
	return tileset->Target();
}

void DoodadEditorPanel::SetTilesets(std::span<const std::string> doodad_tilesets) {
	tileset->SetTilesets(doodad_tilesets);
}

void DoodadEditorPanel::Changed() {
	if (on_change) {
		on_change();
	}
}
