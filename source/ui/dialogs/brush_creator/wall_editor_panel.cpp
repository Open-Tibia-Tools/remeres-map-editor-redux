//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/wall_editor_panel.h"

#include "item_definitions/core/item_definition_store.h"
#include "ui/dialogs/brush_creator/tileset_target_choice.h"
#include "ui/theme.h"
#include "util/common.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/listbox.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <algorithm>
#include <format>

namespace {

	std::string AlignmentLabel(BrushCreator::WallAlignment alignment, size_t count) {
		const std::string_view label = BrushCreator::WallAlignmentLabel(alignment);
		return count == 0 ? std::string(label) : std::format("{}  ({})", label, count);
	}

} // namespace

WallEditorPanel::WallEditorPanel(wxWindow* parent, std::function<void()> on_change_) :
	wxPanel(parent),
	on_change(std::move(on_change_)) {
	auto* box = new wxStaticBoxSizer(wxVERTICAL, this, "Wall brush");
	wxWindow* host = box->GetStaticBox();
	const int gap = Theme::Grid(1);

	export_wall = new wxCheckBox(host, wxID_ANY, "Export the wall brush");
	export_wall->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); });
	box->Add(export_wall, wxSizerFlags().Border(wxALL, gap));

	auto* name_row = new wxBoxSizer(wxHORIZONTAL);
	name_row->Add(new wxStaticText(host, wxID_ANY, "Name:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));
	name = new wxTextCtrl(host, wxID_ANY);
	name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Changed(); });
	name_row->Add(name, wxSizerFlags(1));
	box->Add(name_row, wxSizerFlags().Expand().Border(wxALL, gap));

	auto* columns = new wxBoxSizer(wxHORIZONTAL);
	alignments = new wxListBox(host, wxID_ANY, wxDefaultPosition, wxSize(Theme::Grid(45), -1));
	for (const BrushCreator::WallAlignment alignment : BrushCreator::AllWallAlignments()) {
		alignments->Append(wxstr(AlignmentLabel(alignment, 0)));
	}
	alignments->SetToolTip("Select an alignment, then click candidates to add them to it. The number is how many items it has.");
	alignments->Bind(wxEVT_LISTBOX, [this](wxCommandEvent& event) { SelectAlignment(static_cast<size_t>(std::max(event.GetSelection(), 0))); });
	columns->Add(alignments, wxSizerFlags().Expand().Border(wxRIGHT, gap));

	auto* item_column = new wxBoxSizer(wxVERTICAL);
	items = new ChanceItemList(host, [this] {
		StoreShownRows();
		Changed();
	});
	item_column->Add(items, wxSizerFlags(1).Expand());
	auto* remove = new wxButton(host, wxID_ANY, "Remove item");
	remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (items->RemoveSelected()) {
			StoreShownRows();
			Changed();
		}
	});
	item_column->Add(remove, wxSizerFlags().Border(wxTOP, gap));
	columns->Add(item_column, wxSizerFlags(1).Expand());
	box->Add(columns, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, gap));

	auto* note = new wxStaticText(host, wxID_ANY,
		"Each alignment needs at least one item with a chance above 0; items with chance 0 are recognized as part of the wall "
		"but never placed. Doors are not part of the Brush Creator.");
	note->Wrap(Theme::Grid(110));
	box->Add(note, wxSizerFlags().Expand().Border(wxALL, gap));

	tileset = new TilesetTargetChoice(host, BrushCreator::TilesetPalette::Terrain, [this] { Changed(); });
	box->Add(tileset, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
	alignments->SetSelection(0);
	SelectAlignment(0);
}

void WallEditorPanel::AddToSelectedAlignment(uint16_t id) {
	if (items->Contains(id)) {
		return;
	}
	items->AppendRow(id, BrushCreator::ChanceForNewItem(items->CountRows() == 0));
	StoreShownRows();
	export_wall->SetValue(true);
	Changed();
}

BrushCreator::WallDraft WallEditorPanel::Draft() const {
	BrushCreator::WallDraft draft;
	draft.name = nstr(name->GetValue().Trim().Trim(false));
	for (const BrushCreator::WallAlignment alignment : BrushCreator::AllWallAlignments()) {
		for (const ChanceItemList::Row& row : rows[static_cast<size_t>(alignment)]) {
			const auto definition = g_item_definitions.get(row.id);
			draft.at(alignment).push_back({
				.id = row.id,
				.chance = BrushCreator::ParseChance(row.chance),
				.is_ground = definition && definition.isGroundTile(),
				.in_other_brush = definition && definition.editorData().brush != nullptr,
			});
		}
	}
	return draft;
}

bool WallEditorPanel::ExportEnabled() const {
	return export_wall->GetValue();
}

BrushCreator::TilesetTarget WallEditorPanel::Tileset() const {
	return tileset->Target();
}

void WallEditorPanel::SetTilesets(std::span<const std::string> terrain_tilesets) {
	tileset->SetTilesets(terrain_tilesets);
}

void WallEditorPanel::SelectAlignment(size_t index) {
	if (index >= rows.size()) {
		return;
	}
	selected = index;
	items->SetRows(rows[index]);
}

void WallEditorPanel::StoreShownRows() {
	rows[selected] = items->Rows();
	UpdateAlignmentLabel(selected);
}

void WallEditorPanel::UpdateAlignmentLabel(size_t index) {
	const BrushCreator::WallAlignment alignment = BrushCreator::AllWallAlignments()[index];
	alignments->SetString(static_cast<unsigned int>(index), wxstr(AlignmentLabel(alignment, rows[index].size())));
}

void WallEditorPanel::Changed() {
	if (on_change) {
		on_change();
	}
}
