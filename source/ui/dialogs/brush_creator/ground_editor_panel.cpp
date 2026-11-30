//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/ground_editor_panel.h"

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

namespace {

	constexpr int kDefaultZOrder = 3000;
	constexpr int kMaxZOrder = 100000;

} // namespace

GroundEditorPanel::GroundEditorPanel(wxWindow* parent, std::function<void()> on_change_) :
	wxPanel(parent),
	on_change(std::move(on_change_)) {
	auto* box = new wxStaticBoxSizer(wxVERTICAL, this, "Ground brush");
	wxWindow* host = box->GetStaticBox();
	const int gap = Theme::Grid(1);

	export_ground = new wxCheckBox(host, wxID_ANY, "Export the ground brush");
	export_ground->SetValue(true);
	export_ground->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); });
	box->Add(export_ground, wxSizerFlags().Border(wxALL, gap));

	auto* form = new wxFlexGridSizer(2, gap, Theme::Grid(2));
	form->AddGrowableCol(1);
	form->Add(new wxStaticText(host, wxID_ANY, "Name:"), wxSizerFlags().CenterVertical());
	name = new wxTextCtrl(host, wxID_ANY);
	name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Changed(); });
	form->Add(name, wxSizerFlags().Expand());
	form->Add(new wxStaticText(host, wxID_ANY, "Z-order:"), wxSizerFlags().CenterVertical());
	z_order = new wxSpinCtrl(host, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0, kMaxZOrder, kDefaultZOrder);
	z_order->SetToolTip("Where two grounds meet, the one with the higher z-order draws its border over the other.");
	z_order->Bind(wxEVT_SPINCTRL, [this](wxCommandEvent&) { Changed(); });
	form->Add(z_order);
	box->Add(form, wxSizerFlags().Expand().Border(wxALL, gap));

	items = new ChanceItemList(host, [this] { Changed(); });
	box->Add(items, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, gap));

	auto* remove = new wxButton(host, wxID_ANY, "Remove item");
	remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (items->RemoveSelected()) {
			Changed();
		}
	});
	box->Add(remove, wxSizerFlags().Border(wxALL, gap));

	use_border = new wxCheckBox(host, wxID_ANY, "Use the border as its outer border");
	use_border->SetValue(true);
	use_border->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); });
	box->Add(use_border, wxSizerFlags().Border(wxALL, gap));

	tileset = new TilesetTargetChoice(host, BrushCreator::TilesetPalette::Terrain, [this] { Changed(); });
	box->Add(tileset, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
}

void GroundEditorPanel::AddItem(uint16_t id) {
	if (items->Contains(id)) {
		return;
	}
	items->AppendRow(id, BrushCreator::ChanceForNewItem(items->CountRows() == 0));
	Changed();
}

void GroundEditorPanel::SetItems(std::span<const uint16_t> group) {
	items->DeleteAllItems();
	for (const BrushCreator::GroundVariant& variant : BrushCreator::SuggestVariants(group)) {
		items->AppendRow(variant.id, variant.chance.value_or(0));
	}
	if (name->GetValue().IsEmpty() && !group.empty()) {
		if (const auto definition = g_item_definitions.get(group.front()); definition && !definition.name().empty()) {
			name->ChangeValue(wxstr(definition.name()));
		}
	}
	Changed();
}

BrushCreator::GroundDraft GroundEditorPanel::Draft() const {
	BrushCreator::GroundDraft draft;
	draft.name = nstr(name->GetValue().Trim().Trim(false));
	draft.z_order = z_order->GetValue();
	draft.use_border = use_border->GetValue();
	for (const ChanceItemList::Row& row : items->Rows()) {
		const auto definition = g_item_definitions.get(row.id);
		draft.variants.push_back({
			.id = row.id,
			.chance = BrushCreator::ParseChance(row.chance),
			.is_ground = definition && definition.isGroundTile(),
			.in_other_brush = definition && definition.editorData().brush != nullptr,
		});
	}
	return draft;
}

bool GroundEditorPanel::ExportEnabled() const {
	return export_ground->GetValue();
}

BrushCreator::TilesetTarget GroundEditorPanel::Tileset() const {
	return tileset->Target();
}

void GroundEditorPanel::SetTilesets(std::span<const std::string> terrain_tilesets) {
	tileset->SetTilesets(terrain_tilesets);
}

void GroundEditorPanel::Changed() {
	if (on_change) {
		on_change();
	}
}
