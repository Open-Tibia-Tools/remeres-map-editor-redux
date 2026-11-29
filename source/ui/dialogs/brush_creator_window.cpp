//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator_window.h"

#include "brushes/brush.h"
#include "brushes/ground/auto_border.h"
#include "io/brush_creator_service.h"
#include "item_definitions/core/item_definition_store.h"
#include "ui/controls/item_buttons.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"
#include "ui/gui_ids.h"
#include "ui/main_menubar.h"
#include "util/common.h"
#include "util/virtual_item_grid.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/listbox.h>
#include <wx/radiobut.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/tglbtn.h>

#include <format>
#include <functional>

// The items of one candidate group; a click hands the item to the window.
class CandidateItemGrid : public VirtualItemGrid {
public:
	explicit CandidateItemGrid(wxWindow* parent) :
		VirtualItemGrid(parent, wxID_ANY) {
		SetIconSize(32);
		SetShowLabels(false);
	}

	void SetItems(std::vector<uint16_t> ids) {
		items = std::move(ids);
		selected = 0;
		RefreshGrid();
	}

	std::function<void(uint16_t)> on_pick;

	size_t GetItemCount() const override {
		return items.size();
	}
	uint16_t GetItem(size_t index) const override {
		return index < items.size() ? items[index] : 0;
	}
	wxString GetItemName(size_t index) const override {
		const uint16_t id = GetItem(index);
		if (const auto definition = g_item_definitions.get(id); definition && !definition.name().empty()) {
			return wxstr(std::format("{} ({})", definition.name(), id));
		}
		return wxstr(std::format("Item {}", id));
	}
	wxString GetItemTooltip(size_t index) const override {
		return GetItemName(index);
	}
	bool IsItemSelected(int index) const override {
		return index >= 0 && GetItem(static_cast<size_t>(index)) == selected && selected != 0;
	}

protected:
	void OnItemSelected(int index) override {
		const uint16_t id = GetItem(static_cast<size_t>(index));
		if (id == 0) {
			return;
		}
		selected = id;
		SetSelection(index);
		if (on_pick) {
			on_pick(id);
		}
	}

private:
	std::vector<uint16_t> items;
	uint16_t selected = 0;
};

namespace {

	enum GroundColumn : unsigned int {
		ColumnId,
		ColumnName,
		ColumnChance,
	};

	constexpr int kDefaultZOrder = 3000;
	constexpr int kAddedItemChance = 25;

	BrushCreator::ItemFacts FactsOf(ServerItemId id) {
		const auto definition = g_item_definitions.get(id);
		if (!definition || definition.clientId() == 0) {
			return {};
		}
		const ItemEditorData& editor = definition.editorData();
		return BrushCreator::ItemFacts {
			.id = static_cast<uint16_t>(id),
			.ground = definition.isGroundTile(),
			// The client's "ground border" flag: always on bottom with top order 1.
			.border_like = definition.hasFlag(ItemFlag::AlwaysOnBottom) && definition.attribute(ItemAttributeKey::AlwaysOnTopOrder) == 1,
			.registered_border = definition.hasFlag(ItemFlag::IsBorder),
			.in_brush = editor.brush != nullptr,
			.in_doodad_brush = editor.doodad_brush != nullptr,
		};
	}

	wxString GroupLabel(const std::vector<uint16_t>& group) {
		if (group.size() == 1) {
			return wxstr(std::format("{}", group.front()));
		}
		return wxstr(std::format("{} - {}  ({} items)", group.front(), group.back(), group.size()));
	}

	int ClientIdOf(uint16_t id) {
		const auto definition = g_item_definitions.get(id);
		return definition ? static_cast<int>(definition.clientId()) : 0;
	}

} // namespace

BrushCreatorWindow::BrushCreatorWindow(wxWindow* parent) :
	wxDialog(parent, wxID_ANY, "Brush Creator", wxDefaultPosition, parent ? parent->FromDIP(wxSize(1100, 640)) : wxSize(1100, 640), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
	BuildUI();
	RefreshCandidates();
	SelectEdge(0);
	UpdateProblems();
	CenterOnParent();
}

void BrushCreatorWindow::BuildUI() {
	auto* main_sizer = new wxBoxSizer(wxVERTICAL);
	auto* intro = new wxStaticText(this, wxID_ANY,
		"Build a border and a ground brush from items no brush uses yet. Pick a candidate group, click its items into the "
		"border edges or the ground, then export. The entries go to brush_creator.xml in the client's data folder.");
	intro->Wrap(FromDIP(1050));
	main_sizer->Add(intro, wxSizerFlags().Expand().Border(wxALL, FromDIP(8)));

	auto* columns = new wxBoxSizer(wxHORIZONTAL);
	columns->Add(BuildCandidates(this), wxSizerFlags(3).Expand().Border(wxLEFT | wxRIGHT, FromDIP(8)));
	columns->Add(BuildBorder(this), wxSizerFlags(3).Expand().Border(wxRIGHT, FromDIP(8)));
	columns->Add(BuildGround(this), wxSizerFlags(4).Expand().Border(wxRIGHT, FromDIP(8)));
	main_sizer->Add(columns, wxSizerFlags(1).Expand());

	problems_label = new wxStaticText(this, wxID_ANY, wxEmptyString);
	main_sizer->Add(problems_label, wxSizerFlags().Expand().Border(wxALL, FromDIP(8)));

	auto* buttons = new wxBoxSizer(wxHORIZONTAL);
	buttons->AddStretchSpacer();
	export_button = new wxButton(this, wxID_ANY, "Export");
	export_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnExport(); });
	buttons->Add(export_button, wxSizerFlags().Border(wxRIGHT, FromDIP(6)));
	buttons->Add(new wxButton(this, wxID_CANCEL, "Close"));
	main_sizer->Add(buttons, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8)));
	SetEscapeId(wxID_CANCEL);

	SetSizer(main_sizer);
}

wxWindow* BrushCreatorWindow::BuildCandidates(wxWindow* parent) {
	auto* panel = new wxPanel(parent);
	auto* box = new wxStaticBoxSizer(wxVERTICAL, panel, "Candidates");
	wxWindow* host = box->GetStaticBox();

	pool_choice = new wxChoice(host, wxID_ANY);
	for (const BrushCreator::Pool pool : BrushCreator::AllPools()) {
		pool_choice->Append(wxstr(BrushCreator::Label(pool)));
	}
	pool_choice->SetSelection(0);
	pool_choice->SetToolTip("Unregistered borders: items drawn like borders that no <border> uses.\nUnassigned grounds: ground items no ground brush uses.");
	pool_choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { OnPoolChanged(); });
	box->Add(pool_choice, wxSizerFlags().Expand().Border(wxALL, FromDIP(4)));

	group_list = new wxListBox(host, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(-1, 140)));
	group_list->SetToolTip("Runs of consecutive item ids: new borders and grounds are usually added to a client together.");
	group_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { OnGroupChanged(); });
	box->Add(group_list, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, FromDIP(4)));

	candidate_grid = new CandidateItemGrid(host);
	candidate_grid->SetMinSize(FromDIP(wxSize(-1, 180)));
	candidate_grid->on_pick = [this](uint16_t id) { OnCandidatePicked(id); };
	box->Add(candidate_grid, wxSizerFlags(1).Expand().Border(wxALL, FromDIP(4)));

	box->Add(new wxStaticText(host, wxID_ANY, "Clicking an item:"), wxSizerFlags().Border(wxLEFT | wxRIGHT, FromDIP(4)));
	pick_to_border = new wxRadioButton(host, wxID_ANY, "fills the selected border edge", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
	pick_to_ground = new wxRadioButton(host, wxID_ANY, "adds it to the ground brush");
	box->Add(pick_to_border, wxSizerFlags().Border(wxLEFT | wxRIGHT, FromDIP(4)));
	box->Add(pick_to_ground, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(4)));

	auto* group_buttons = new wxBoxSizer(wxHORIZONTAL);
	auto* as_border = new wxButton(host, wxID_ANY, "Group as border");
	as_border->SetToolTip("Fills the 12 edges with the group's first 12 items in the order n, e, s, w, corners, diagonals.");
	as_border->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FillBorderFromGroup(); });
	auto* as_ground = new wxButton(host, wxID_ANY, "Group as ground");
	as_ground->SetToolTip("Replaces the ground items with the group: the first item gets the main chance.");
	as_ground->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FillGroundFromGroup(); });
	group_buttons->Add(as_border, wxSizerFlags(1).Border(wxRIGHT, FromDIP(4)));
	group_buttons->Add(as_ground, wxSizerFlags(1));
	box->Add(group_buttons, wxSizerFlags().Expand().Border(wxALL, FromDIP(4)));

	panel->SetSizer(box);
	return panel;
}

wxWindow* BrushCreatorWindow::BuildBorder(wxWindow* parent) {
	auto* panel = new wxPanel(parent);
	auto* box = new wxStaticBoxSizer(wxVERTICAL, panel, "Border");
	wxWindow* host = box->GetStaticBox();

	export_border = new wxCheckBox(host, wxID_ANY, "Export the border");
	export_border->SetValue(true);
	export_border->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { UpdateProblems(); });
	box->Add(export_border, wxSizerFlags().Border(wxALL, FromDIP(4)));

	// Rows: sides, corners, diagonals.
	auto* grid = new wxFlexGridSizer(4, FromDIP(6), FromDIP(6));
	for (const BrushCreator::Edge edge : BrushCreator::AllEdges()) {
		const size_t index = static_cast<size_t>(edge);
		auto* cell = new wxBoxSizer(wxVERTICAL);
		auto* button = new ItemToggleButton(host, RENDER_SIZE_32x32, 0);
		button->SetToolTip(wxstr(std::format("{} ({})", BrushCreator::EdgeLabel(edge), BrushCreator::EdgeKey(edge))));
		button->Bind(wxEVT_TOGGLEBUTTON, [this, index](wxCommandEvent&) { SelectEdge(index); });
		edge_buttons[index] = button;
		cell->Add(button, wxSizerFlags().CenterHorizontal());
		cell->Add(new wxStaticText(host, wxID_ANY, wxstr(BrushCreator::EdgeKey(edge))), wxSizerFlags().CenterHorizontal());
		edge_ids[index] = new wxStaticText(host, wxID_ANY, "-");
		cell->Add(edge_ids[index], wxSizerFlags().CenterHorizontal());
		grid->Add(cell);
	}
	box->Add(grid, wxSizerFlags().Border(wxALL, FromDIP(6)));

	auto* clear = new wxButton(host, wxID_ANY, "Clear edge");
	clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetEdge(selected_edge, 0); });
	box->Add(clear, wxSizerFlags().Border(wxALL, FromDIP(4)));

	auto* note = new wxStaticText(host, wxID_ANY,
		"Select an edge, then click a candidate. n/e/s/w are the sides, c* the outer corners, d* the inner (diagonal) corners.");
	note->Wrap(FromDIP(300));
	box->Add(note, wxSizerFlags().Expand().Border(wxALL, FromDIP(4)));

	panel->SetSizer(box);
	return panel;
}

wxWindow* BrushCreatorWindow::BuildGround(wxWindow* parent) {
	auto* panel = new wxPanel(parent);
	auto* box = new wxStaticBoxSizer(wxVERTICAL, panel, "Ground brush");
	wxWindow* host = box->GetStaticBox();

	export_ground = new wxCheckBox(host, wxID_ANY, "Export the ground brush");
	export_ground->SetValue(true);
	export_ground->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { UpdateProblems(); });
	box->Add(export_ground, wxSizerFlags().Border(wxALL, FromDIP(4)));

	auto* form = new wxFlexGridSizer(2, FromDIP(4), FromDIP(6));
	form->AddGrowableCol(1);
	form->Add(new wxStaticText(host, wxID_ANY, "Name:"), wxSizerFlags().CenterVertical());
	ground_name = new wxTextCtrl(host, wxID_ANY);
	ground_name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { UpdateProblems(); });
	form->Add(ground_name, wxSizerFlags().Expand());
	form->Add(new wxStaticText(host, wxID_ANY, "Z-order:"), wxSizerFlags().CenterVertical());
	ground_z_order = new wxSpinCtrl(host, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0, 100000, kDefaultZOrder);
	ground_z_order->SetToolTip("Where two grounds meet, the one with the higher z-order draws its border over the other.");
	ground_z_order->Bind(wxEVT_SPINCTRL, [this](wxCommandEvent&) { UpdateProblems(); });
	form->Add(ground_z_order);
	box->Add(form, wxSizerFlags().Expand().Border(wxALL, FromDIP(4)));

	ground_items = new wxDataViewListCtrl(host, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(-1, 220)), wxDV_ROW_LINES | wxDV_SINGLE);
	ground_items->AppendTextColumn("Item", wxDATAVIEW_CELL_INERT, FromDIP(70));
	ground_items->AppendTextColumn("Name", wxDATAVIEW_CELL_INERT, FromDIP(170));
	ground_items->AppendTextColumn("Chance", wxDATAVIEW_CELL_EDITABLE, FromDIP(70));
	ground_items->SetToolTip("Double-click a chance to edit it. Each item is placed with its chance out of the total.");
	ground_items->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, [this](wxDataViewEvent&) { UpdateProblems(); });
	box->Add(ground_items, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT, FromDIP(4)));

	auto* remove = new wxButton(host, wxID_ANY, "Remove item");
	remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { RemoveGroundItem(); });
	box->Add(remove, wxSizerFlags().Border(wxALL, FromDIP(4)));

	ground_use_border = new wxCheckBox(host, wxID_ANY, "Use the border as its outer border");
	ground_use_border->SetValue(true);
	ground_use_border->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { UpdateProblems(); });
	box->Add(ground_use_border, wxSizerFlags().Border(wxALL, FromDIP(4)));

	auto* tileset_row = new wxBoxSizer(wxHORIZONTAL);
	tileset_row->Add(new wxStaticText(host, wxID_ANY, "Add to Terrain tileset:"), wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(6)));
	tileset_choice = new wxChoice(host, wxID_ANY);
	tileset_choice->Append("(none)");
	for (const std::string& name : BrushCreatorService::TerrainTilesets()) {
		tileset_choice->Append(wxstr(name));
	}
	tileset_choice->SetSelection(0);
	tileset_row->Add(tileset_choice, wxSizerFlags(1));
	box->Add(tileset_row, wxSizerFlags().Expand().Border(wxALL, FromDIP(4)));

	panel->SetSizer(box);
	return panel;
}

void BrushCreatorWindow::RefreshCandidates() {
	const int pool_index = pool_choice->GetSelection();
	const auto pools = BrushCreator::AllPools();
	const BrushCreator::Pool pool = pools[pool_index >= 0 && static_cast<size_t>(pool_index) < pools.size() ? pool_index : 0];

	std::vector<uint16_t> ids;
	for (const ServerItemId id : g_item_definitions.allIds()) {
		if (id < 100) {
			continue; // meta items
		}
		const BrushCreator::ItemFacts facts = FactsOf(id);
		if (facts.id != 0 && BrushCreator::InPool(pool, facts)) {
			ids.push_back(facts.id);
		}
	}
	groups = BrushCreator::GroupConsecutive(std::move(ids));

	group_list->Freeze();
	group_list->Clear();
	for (const auto& group : groups) {
		group_list->Append(GroupLabel(group));
	}
	group_list->Thaw();
	if (!groups.empty()) {
		group_list->SetSelection(0);
	}
	OnGroupChanged();
}

void BrushCreatorWindow::OnPoolChanged() {
	RefreshCandidates();
	// Border pieces usually go into the border, grounds into the ground brush.
	const bool borders = pool_choice->GetSelection() == static_cast<int>(BrushCreator::Pool::UnregisteredBorders);
	pick_to_border->SetValue(borders);
	pick_to_ground->SetValue(!borders);
}

const std::vector<uint16_t>* BrushCreatorWindow::SelectedGroup() const {
	const int index = group_list->GetSelection();
	if (index == wxNOT_FOUND || static_cast<size_t>(index) >= groups.size()) {
		return nullptr;
	}
	return &groups[static_cast<size_t>(index)];
}

void BrushCreatorWindow::OnGroupChanged() {
	const std::vector<uint16_t>* group = SelectedGroup();
	candidate_grid->SetItems(group ? *group : std::vector<uint16_t> {});
}

void BrushCreatorWindow::OnCandidatePicked(uint16_t id) {
	if (pick_to_ground->GetValue()) {
		AddGroundItem(id, GroundVariants().empty() ? 2500 : kAddedItemChance);
		UpdateProblems();
		return;
	}
	SetEdge(selected_edge, id);
	SelectEdge((selected_edge + 1) % BrushCreator::EdgeCount); // the next edge, so a run is clicked in quickly
}

void BrushCreatorWindow::SelectEdge(size_t index) {
	selected_edge = index;
	for (size_t i = 0; i < edge_buttons.size(); ++i) {
		edge_buttons[i]->SetValue(i == index);
	}
}

void BrushCreatorWindow::SetEdge(size_t index, uint16_t id) {
	const auto edge = static_cast<BrushCreator::Edge>(index);
	border.set(edge, id);
	edge_buttons[index]->SetSprite(id == 0 ? 0 : ClientIdOf(id));
	edge_ids[index]->SetLabel(id == 0 ? wxString("-") : wxString::Format("%u", static_cast<unsigned>(id)));
	edge_ids[index]->GetParent()->Layout();
	UpdateProblems();
}

void BrushCreatorWindow::FillBorderFromGroup() {
	const std::vector<uint16_t>* group = SelectedGroup();
	if (!group) {
		return;
	}
	const BrushCreator::BorderDraft suggested = BrushCreator::SuggestBorder(*group);
	for (size_t index = 0; index < BrushCreator::EdgeCount; ++index) {
		SetEdge(index, suggested.edges[index]);
	}
	SelectEdge(0);
}

void BrushCreatorWindow::AddGroundItem(uint16_t id, int chance) {
	for (unsigned int row = 0; row < ground_items->GetItemCount(); ++row) {
		if (ground_items->GetTextValue(row, ColumnId) == wxString::Format("%u", static_cast<unsigned>(id))) {
			return; // already listed
		}
	}
	wxString name;
	if (const auto definition = g_item_definitions.get(id)) {
		name = wxstr(definition.name());
	}
	wxVector<wxVariant> row;
	row.push_back(wxVariant(wxString::Format("%u", static_cast<unsigned>(id))));
	row.push_back(wxVariant(name));
	row.push_back(wxVariant(wxString::Format("%d", chance)));
	ground_items->AppendItem(row);
}

void BrushCreatorWindow::FillGroundFromGroup() {
	const std::vector<uint16_t>* group = SelectedGroup();
	if (!group) {
		return;
	}
	ground_items->DeleteAllItems();
	for (const BrushCreator::GroundVariant& variant : BrushCreator::SuggestVariants(*group)) {
		AddGroundItem(variant.id, variant.chance);
	}
	if (ground_name->GetValue().IsEmpty()) {
		if (const auto definition = g_item_definitions.get(group->front()); definition && !definition.name().empty()) {
			ground_name->ChangeValue(wxstr(definition.name()));
		}
	}
	UpdateProblems();
}

void BrushCreatorWindow::RemoveGroundItem() {
	const int row = ground_items->GetSelectedRow();
	if (row != wxNOT_FOUND) {
		ground_items->DeleteItem(static_cast<unsigned int>(row));
		UpdateProblems();
	}
}

std::vector<BrushCreator::GroundVariant> BrushCreatorWindow::GroundVariants() const {
	std::vector<BrushCreator::GroundVariant> variants;
	for (unsigned int row = 0; row < ground_items->GetItemCount(); ++row) {
		unsigned long id = 0;
		long chance = 0;
		ground_items->GetTextValue(row, ColumnId).ToULong(&id);
		if (!ground_items->GetTextValue(row, ColumnChance).Trim().Trim(false).ToLong(&chance)) {
			chance = -1; // not a number: reported as a negative chance
		}
		const auto definition = g_item_definitions.get(static_cast<ServerItemId>(id));
		variants.push_back({ .id = static_cast<uint16_t>(id), .chance = static_cast<int>(chance), .is_ground = definition && definition.isGroundTile() });
	}
	return variants;
}

BrushCreator::ExportInput BrushCreatorWindow::CollectInput(std::vector<std::string>& names, std::vector<uint32_t>& border_ids) const {
	names.clear();
	for (const auto& [name, brush] : g_brushes.getMap()) {
		names.push_back(name);
	}
	border_ids.clear();
	for (const auto& [id, auto_border] : g_brushes.getBorders()) {
		border_ids.push_back(id);
	}

	BrushCreator::ExportInput input;
	input.border = border;
	input.export_border = export_border->GetValue();
	input.export_ground = export_ground->GetValue();
	input.ground.name = nstr(ground_name->GetValue().Trim().Trim(false));
	input.ground.variants = GroundVariants();
	input.ground.z_order = ground_z_order->GetValue();
	input.ground.use_border = ground_use_border->GetValue();
	input.existing_brush_names = names;
	input.existing_border_ids = border_ids;
	return input;
}

void BrushCreatorWindow::UpdateProblems() {
	if (!problems_label) {
		return;
	}
	std::vector<std::string> names;
	std::vector<uint32_t> border_ids;
	const std::vector<std::string> problems = BrushCreator::Validate(CollectInput(names, border_ids));
	if (problems.empty()) {
		problems_label->SetLabel("Ready to export.");
	} else {
		// A few lines at most: a long list (e.g. every item of a group) would squeeze the window.
		constexpr size_t kShownProblems = 3;
		wxString text;
		for (size_t index = 0; index < problems.size() && index < kShownProblems; ++index) {
			if (!text.IsEmpty()) {
				text << "\n";
			}
			text << wxstr(problems[index]);
		}
		if (problems.size() > kShownProblems) {
			text << wxString::Format("\n...and %zu more.", problems.size() - kShownProblems);
		}
		problems_label->SetLabel(text);
	}
	export_button->Enable(problems.empty());
	Layout();
}

void BrushCreatorWindow::OnExport() {
	std::vector<std::string> names;
	std::vector<uint32_t> border_ids;
	BrushCreatorService::ExportRequest request;
	request.input = CollectInput(names, border_ids);
	if (request.input.export_ground && tileset_choice->GetSelection() > 0) {
		request.terrain_tileset = nstr(tileset_choice->GetStringSelection());
	}

	const BrushCreatorService::ExportResult result = BrushCreatorService::Export(request);
	if (!result.ok) {
		wxString message = wxstr(result.error);
		if (!result.written_files.empty()) {
			message << "\n\nAlready written:";
			for (const std::string& file : result.written_files) {
				message << "\n" << wxstr(file);
			}
		}
		DialogUtil::PopupDialog(this, "Brush Creator", message, wxOK | wxICON_ERROR);
		return;
	}

	wxString message = "Exported";
	if (result.border_id) {
		message << wxString::Format(" border %u", *result.border_id);
	}
	if (request.input.export_ground) {
		message << (result.border_id ? " and" : "") << " ground brush \"" << wxstr(request.input.ground.name) << "\"";
	}
	message << " to:";
	for (const std::string& file : result.written_files) {
		message << "\n" << wxstr(file);
	}
	message << "\n\nReload the data files now to use them?";
	if (DialogUtil::PopupDialog(this, "Brush Creator", message, wxYES_NO | wxICON_INFORMATION) == wxID_YES) {
		wxCommandEvent reload(wxEVT_MENU, MAIN_FRAME_MENU + MenuBar::RELOAD_DATA);
		if (g_gui.root) {
			g_gui.root->GetEventHandler()->ProcessEvent(reload);
		}
		candidate_grid->ClearCache(); // sprites were reloaded
		RefreshCandidates(); // the exported items are no longer candidates
		for (size_t index = 0; index < BrushCreator::EdgeCount; ++index) {
			SetEdge(index, border.edges[index]); // sprites were reloaded too
		}
	}
	UpdateProblems();
}
