//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/border_editor_panel.h"

#include "item_definitions/core/item_definition_store.h"
#include "ui/controls/item_buttons.h"
#include "ui/theme.h"
#include "util/common.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/gbsizer.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/tglbtn.h>

#include <algorithm>
#include <format>
#include <string>

namespace {

	constexpr int kNoSprite = 0; // DCButton::SetSprite: 0 shows no sprite

	int SpriteOf(std::optional<uint16_t> id) {
		if (!id) {
			return kNoSprite;
		}
		const auto definition = g_item_definitions.get(*id);
		return definition ? static_cast<int>(definition.clientId()) : kNoSprite;
	}

} // namespace

BorderEditorPanel::BorderEditorPanel(wxWindow* parent, std::function<void()> on_change_) :
	wxPanel(parent),
	on_change(std::move(on_change_)) {
	auto* box = new wxStaticBoxSizer(wxVERTICAL, this, "Border");
	wxWindow* host = box->GetStaticBox();
	const int gap = Theme::Grid(1);

	export_border = new wxCheckBox(host, wxID_ANY, "Export the border");
	export_border->SetValue(true);
	export_border->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
		if (on_change) {
			on_change();
		}
	});
	box->Add(export_border, wxSizerFlags().Border(wxALL, gap));

	// The edges sit where their pieces lie around the ground, so the panel shows the border as it will be
	// painted: sides and outer corners around the ground, the inner corners in a block of their own.
	auto* outer = new wxGridBagSizer(Theme::Grid(2), Theme::Grid(2));
	auto* inner = new wxGridBagSizer(Theme::Grid(2), Theme::Grid(2));
	ground_preview = new ItemButton(host, RENDER_SIZE_32x32, kNoSprite);
	ground_preview->SetToolTip("The ground brush's first item: the border is drawn around it.");
	auto* ground_cell = new wxBoxSizer(wxVERTICAL);
	ground_cell->Add(ground_preview, wxSizerFlags().CenterHorizontal());
	ground_cell->Add(new wxStaticText(host, wxID_ANY, "ground"), wxSizerFlags().CenterHorizontal());
	outer->Add(ground_cell, wxGBPosition(1, 1), wxDefaultSpan, wxALIGN_CENTER_HORIZONTAL);
	for (const BrushCreator::Edge edge : BrushCreator::AllEdges()) {
		const size_t index = static_cast<size_t>(edge);
		auto* cell = new wxBoxSizer(wxVERTICAL);
		auto* button = new ItemToggleButton(host, RENDER_SIZE_32x32, kNoSprite);
		button->SetToolTip(wxstr(std::format("Cell \"{}\": shows and saves border edge \"{}\" ({})", BrushCreator::PreviewLabel(edge), BrushCreator::EdgeKey(edge), BrushCreator::EdgeLabel(edge))));
		button->Bind(wxEVT_TOGGLEBUTTON, [this, index](wxCommandEvent&) { SelectEdge(index); });
		edge_buttons[index] = button;
		cell->Add(button, wxSizerFlags().CenterHorizontal());
		cell->Add(new wxStaticText(host, wxID_ANY, wxstr(BrushCreator::PreviewLabel(edge))), wxSizerFlags().CenterHorizontal());
		edge_ids[index] = new wxStaticText(host, wxID_ANY, "-");
		cell->Add(edge_ids[index], wxSizerFlags().CenterHorizontal());
		const BrushCreator::EdgeCell place = BrushCreator::PreviewCell(edge);
		(place.inner ? inner : outer)->Add(cell, wxGBPosition(place.row, place.column), wxDefaultSpan, wxALIGN_CENTER_HORIZONTAL);
	}
	auto* blocks = new wxBoxSizer(wxHORIZONTAL);
	blocks->Add(outer);
	blocks->AddSpacer(Theme::Grid(4));
	blocks->Add(inner, wxSizerFlags().Top());
	box->Add(blocks, wxSizerFlags().Border(wxALL, Theme::Grid(2)));

	unsure_label = new wxStaticText(host, wxID_ANY, wxEmptyString);
	unsure_label->SetForegroundColour(Theme::Get(Theme::Role::Warning));
	box->Add(unsure_label, wxSizerFlags().Border(wxLEFT | wxRIGHT, gap));

	auto* clear = new wxButton(host, wxID_ANY, "Clear edge");
	clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetEdge(selected_edge, std::nullopt); });
	box->Add(clear, wxSizerFlags().Border(wxALL, gap));

	auto* note = new wxStaticText(host, wxID_ANY,
		"Select a cell, then click a candidate. The cells are named as in BME and show the piece that lies there around the ground: cell n shows the \"s\" piece, cell cnw the \"cse\" piece, and so on (the tooltip names the saved edge). Right: the inner corners.");
	note->Wrap(Theme::Grid(75));
	box->Add(note, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
	SelectEdge(0);
}

void BorderEditorPanel::AssignToSelectedEdge(uint16_t id) {
	SetEdge(selected_edge, id);
	SelectEdge((selected_edge + 1) % BrushCreator::EdgeCount);
}

void BorderEditorPanel::SetDraft(const BrushCreator::BorderDraft& new_draft, std::span<const uint16_t> unsure) {
	for (size_t index = 0; index < BrushCreator::EdgeCount; ++index) {
		const std::optional<uint16_t> id = new_draft.edges[index];
		ShowEdge(index, id);
		unsure_edges[index] = id && std::ranges::find(unsure, *id) != unsure.end();
	}
	ShowUnsureEdges();
	SelectEdge(0);
	Notify(); // once for the whole draft
}

bool BorderEditorPanel::ExportEnabled() const {
	return export_border->GetValue();
}

void BorderEditorPanel::SetGroundPreview(std::optional<uint16_t> id) {
	ground_id = id;
	ground_preview->SetSprite(SpriteOf(id));
}

void BorderEditorPanel::DetachSprites() {
	ground_preview->SetSprite(kNoSprite);
	for (ItemToggleButton* button : edge_buttons) {
		button->SetSprite(kNoSprite);
	}
}

void BorderEditorPanel::RebindSprites() {
	ground_preview->SetSprite(SpriteOf(ground_id));
	for (size_t index = 0; index < BrushCreator::EdgeCount; ++index) {
		edge_buttons[index]->SetSprite(SpriteOf(draft.edges[index]));
	}
}

void BorderEditorPanel::SelectEdge(size_t index) {
	selected_edge = index;
	for (size_t i = 0; i < edge_buttons.size(); ++i) {
		edge_buttons[i]->SetValue(i == index);
	}
}

void BorderEditorPanel::SetEdge(size_t index, std::optional<uint16_t> id) {
	ShowEdge(index, id);
	if (unsure_edges[index]) {
		unsure_edges[index] = false; // the author chose this edge's item
		ShowUnsureEdges();
	}
	Notify();
}

void BorderEditorPanel::ShowEdge(size_t index, std::optional<uint16_t> id) {
	draft.edges[index] = id;
	edge_buttons[index]->SetSprite(SpriteOf(id));
	edge_ids[index]->SetLabel(id ? wxstr(std::format("{}", *id)) : wxString("-"));
	edge_ids[index]->GetParent()->Layout();
}

void BorderEditorPanel::ShowUnsureEdges() {
	std::string unsure_text;
	for (size_t index = 0; index < BrushCreator::EdgeCount; ++index) {
		if (unsure_edges[index] && draft.edges[index]) {
			unsure_text += (unsure_text.empty() ? "" : ", ") + std::format("{}", *draft.edges[index]);
		}
	}
	unsure_label->SetLabel(unsure_text.empty() ? wxString() : wxstr("Check these, their edge was guessed: " + unsure_text));
	unsure_label->Wrap(Theme::Grid(75));
	Layout(); // the warning may now take another number of lines: move the controls below it
}

void BorderEditorPanel::Notify() {
	if (on_change) {
		on_change();
	}
}
