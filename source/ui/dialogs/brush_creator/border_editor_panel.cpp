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
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/tglbtn.h>

#include <format>
#include <string>

namespace {

	constexpr int kEdgeColumns = 4; // rows: sides, outer corners, inner corners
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

	auto* grid = new wxFlexGridSizer(kEdgeColumns, Theme::Grid(2), Theme::Grid(2));
	for (const BrushCreator::Edge edge : BrushCreator::AllEdges()) {
		const size_t index = static_cast<size_t>(edge);
		auto* cell = new wxBoxSizer(wxVERTICAL);
		auto* button = new ItemToggleButton(host, RENDER_SIZE_32x32, kNoSprite);
		button->SetToolTip(wxstr(std::format("{} ({})", BrushCreator::EdgeLabel(edge), BrushCreator::EdgeKey(edge))));
		button->Bind(wxEVT_TOGGLEBUTTON, [this, index](wxCommandEvent&) { SelectEdge(index); });
		edge_buttons[index] = button;
		cell->Add(button, wxSizerFlags().CenterHorizontal());
		cell->Add(new wxStaticText(host, wxID_ANY, wxstr(BrushCreator::EdgeKey(edge))), wxSizerFlags().CenterHorizontal());
		edge_ids[index] = new wxStaticText(host, wxID_ANY, "-");
		cell->Add(edge_ids[index], wxSizerFlags().CenterHorizontal());
		grid->Add(cell);
	}
	box->Add(grid, wxSizerFlags().Border(wxALL, Theme::Grid(2)));

	auto* clear = new wxButton(host, wxID_ANY, "Clear edge");
	clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetEdge(selected_edge, std::nullopt); });
	box->Add(clear, wxSizerFlags().Border(wxALL, gap));

	auto* note = new wxStaticText(host, wxID_ANY,
		"Select an edge, then click a candidate. n/e/s/w are the sides, c* the outer corners, d* the inner (diagonal) corners.");
	note->Wrap(Theme::Grid(75));
	box->Add(note, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
	SelectEdge(0);
}

void BorderEditorPanel::AssignToSelectedEdge(uint16_t id) {
	SetEdge(selected_edge, id);
	SelectEdge((selected_edge + 1) % BrushCreator::EdgeCount);
}

void BorderEditorPanel::SetDraft(const BrushCreator::BorderDraft& new_draft) {
	for (size_t index = 0; index < BrushCreator::EdgeCount; ++index) {
		SetEdge(index, new_draft.edges[index]);
	}
	SelectEdge(0);
}

bool BorderEditorPanel::ExportEnabled() const {
	return export_border->GetValue();
}

void BorderEditorPanel::DetachSprites() {
	for (ItemToggleButton* button : edge_buttons) {
		button->SetSprite(kNoSprite);
	}
}

void BorderEditorPanel::RebindSprites() {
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
	draft.edges[index] = id;
	edge_buttons[index]->SetSprite(SpriteOf(id));
	edge_ids[index]->SetLabel(id ? wxstr(std::format("{}", *id)) : wxString("-"));
	edge_ids[index]->GetParent()->Layout();
	if (on_change) {
		on_change();
	}
}
