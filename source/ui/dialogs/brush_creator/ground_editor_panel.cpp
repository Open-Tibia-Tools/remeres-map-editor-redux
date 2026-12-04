//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/ground_editor_panel.h"

#include "io/brush_creator_service.h"
#include "item_definitions/core/item_definition_store.h"
#include "ui/theme.h"
#include "util/common.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dataview.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <algorithm>
#include <charconv>
#include <format>
#include <optional>

namespace {

	enum class GroundColumn : unsigned int {
		Id,
		Name,
		Chance,
	};

	constexpr unsigned int Column(GroundColumn column) noexcept {
		return static_cast<unsigned int>(column);
	}

	constexpr int kDefaultZOrder = 3000;
	constexpr int kMaxZOrder = 100000;

	std::optional<uint16_t> ParseId(const wxString& text) {
		const std::string value = nstr(text);
		uint16_t id = 0;
		const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), id);
		if (value.empty() || error != std::errc() || end != value.data() + value.size()) {
			return std::nullopt;
		}
		return id;
	}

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

	items = new wxDataViewListCtrl(host, wxID_ANY, wxDefaultPosition, wxSize(-1, Theme::Grid(55)), wxDV_ROW_LINES | wxDV_SINGLE);
	items->AppendTextColumn("Item", wxDATAVIEW_CELL_INERT, Theme::Grid(18));
	items->AppendTextColumn("Name", wxDATAVIEW_CELL_INERT, Theme::Grid(42));
	items->AppendTextColumn("Chance", wxDATAVIEW_CELL_EDITABLE, Theme::Grid(18));
	items->SetToolTip("Double-click a chance to edit it. Each item is placed with its chance out of the total.");
	items->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, [this](wxDataViewEvent&) { Changed(); });
	box->Add(items, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, gap));

	auto* remove = new wxButton(host, wxID_ANY, "Remove item");
	remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (const int row = items->GetSelectedRow(); row != wxNOT_FOUND) {
			items->DeleteItem(static_cast<unsigned int>(row));
			Changed();
		}
	});
	box->Add(remove, wxSizerFlags().Border(wxALL, gap));

	use_border = new wxCheckBox(host, wxID_ANY, "Use the border as its outer border");
	use_border->SetValue(true);
	use_border->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); });
	box->Add(use_border, wxSizerFlags().Border(wxALL, gap));

	auto* tileset_row = new wxBoxSizer(wxHORIZONTAL);
	tileset_row->Add(new wxStaticText(host, wxID_ANY, "Add to Terrain tileset:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));
	tileset_choice = new wxChoice(host, wxID_ANY);
	tileset_choice->Append("(none)");
	for (const std::string& tileset : BrushCreatorService::TerrainTilesets()) {
		tileset_choice->Append(wxstr(tileset));
	}
	tileset_choice->SetSelection(0);
	tileset_row->Add(tileset_choice, wxSizerFlags(1));
	box->Add(tileset_row, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
}

void GroundEditorPanel::AddItem(uint16_t id) {
	if (Contains(id)) {
		return;
	}
	AppendRow(id, BrushCreator::ChanceForNewItem(items->GetItemCount() == 0));
	Changed();
}

void GroundEditorPanel::SetItems(std::span<const uint16_t> group) {
	items->DeleteAllItems();
	for (const BrushCreator::GroundVariant& variant : BrushCreator::SuggestVariants(group)) {
		AppendRow(variant.id, variant.chance.value_or(0));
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
	for (unsigned int row = 0; row < RowCount(); ++row) {
		const std::optional<uint16_t> id = ParseId(items->GetTextValue(row, Column(GroundColumn::Id)));
		if (!id) {
			continue; // rows are only added with an id
		}
		const auto definition = g_item_definitions.get(*id);
		draft.variants.push_back({
			.id = *id,
			.chance = BrushCreator::ParseChance(nstr(items->GetTextValue(row, Column(GroundColumn::Chance)))),
			.is_ground = definition && definition.isGroundTile(),
		});
	}
	return draft;
}

bool GroundEditorPanel::ExportEnabled() const {
	return export_ground->GetValue();
}

std::string GroundEditorPanel::TerrainTileset() const {
	return tileset_choice->GetSelection() > 0 ? nstr(tileset_choice->GetStringSelection()) : std::string();
}

void GroundEditorPanel::AppendRow(uint16_t id, int chance) {
	wxString item_name;
	if (const auto definition = g_item_definitions.get(id)) {
		item_name = wxstr(definition.name());
	}
	wxVector<wxVariant> row;
	row.push_back(wxVariant(wxstr(std::format("{}", id))));
	row.push_back(wxVariant(item_name));
	row.push_back(wxVariant(wxstr(std::format("{}", chance))));
	items->AppendItem(row);
}

unsigned int GroundEditorPanel::RowCount() const {
	return static_cast<unsigned int>(std::max(items->GetItemCount(), 0));
}

bool GroundEditorPanel::Contains(uint16_t id) const {
	for (unsigned int row = 0; row < RowCount(); ++row) {
		if (ParseId(items->GetTextValue(row, Column(GroundColumn::Id))) == id) {
			return true;
		}
	}
	return false;
}

void GroundEditorPanel::Changed() {
	if (on_change) {
		on_change();
	}
}
