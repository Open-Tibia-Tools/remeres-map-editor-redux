//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/candidate_panel.h"

#include "brushes/creator/brush_creator_model.h"
#include "item_definitions/core/item_definition_store.h"
#include "ui/theme.h"
#include "util/common.h"
#include "util/virtual_item_grid.h"

#include <wx/button.h>
#include <wx/choice.h>
#include <wx/listbox.h>
#include <wx/radiobut.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>

#include <algorithm>
#include <format>
#include <optional>
#include <string>

// The items of one candidate group. Every click on an item is a pick, also a second click on the item
// that is already selected (it can go into several edges).
class CandidateItemGrid : public VirtualItemGrid {
public:
	explicit CandidateItemGrid(wxWindow* parent) :
		VirtualItemGrid(parent, wxID_ANY) {
		SetIconSize(32);
		SetShowLabels(false);
	}

	std::function<void(uint16_t)> on_pick;

	void SetItems(std::span<const uint16_t> ids) {
		items.assign(ids.begin(), ids.end());
		SetSelection(-1); // the old index means nothing in the new list
		RefreshGrid();
	}

	size_t GetItemCount() const override {
		return items.size();
	}
	uint16_t GetItem(size_t index) const override {
		return index < items.size() ? items[index] : 0;
	}
	wxString GetItemName(size_t index) const override {
		if (index >= items.size()) {
			return wxEmptyString;
		}
		const uint16_t id = items[index];
		if (const auto definition = g_item_definitions.get(id); definition && !definition.name().empty()) {
			return wxstr(std::format("{} ({})", definition.name(), id));
		}
		return wxstr(std::format("Item {}", id));
	}
	wxString GetItemTooltip(size_t index) const override {
		return GetItemName(index);
	}

protected:
	void OnMouseDown(wxMouseEvent& event) override {
		const int index = HitTest(event.GetX(), event.GetY());
		const auto as_slot = [](int value) { return value >= 0 ? std::optional<size_t>(static_cast<size_t>(value)) : std::nullopt; };
		switch (BrushCreator::DecideCandidateClick(as_slot(index), as_slot(GetSelection()))) {
			case BrushCreator::CandidateClick::PickSelected:
				Pick(index); // SetSelection skips an unchanged index
				break;
			case BrushCreator::CandidateClick::Select:
				SetSelection(index); // picks through OnItemSelected
				break;
			case BrushCreator::CandidateClick::None:
				break;
		}
		event.Skip();
	}

	void OnItemSelected(int index) override {
		Pick(index);
	}

private:
	void Pick(int index) {
		if (index >= 0 && static_cast<size_t>(index) < items.size() && on_pick) {
			on_pick(items[static_cast<size_t>(index)]);
		}
	}

	std::vector<uint16_t> items;
};

namespace {

	std::optional<BrushCreator::ItemFacts> FactsOf(ServerItemId id) {
		// Brushes store 16-bit item ids; a wider id would be cut to another item.
		const std::optional<uint16_t> brush_id = BrushCreator::BrushItemId(id);
		if (!brush_id) {
			return std::nullopt;
		}
		const auto definition = g_item_definitions.get(id);
		if (!definition || definition.clientId() == 0) {
			return std::nullopt; // no sprite to show
		}
		const ItemEditorData& editor = definition.editorData();
		return BrushCreator::ItemFacts {
			.id = *brush_id,
			.ground = definition.isGroundTile(),
			// The client's "ground border" flag: always on bottom with top order 1.
			.border_like = definition.hasFlag(ItemFlag::AlwaysOnBottom) && definition.attribute(ItemAttributeKey::AlwaysOnTopOrder) == 1,
			.registered_border = definition.hasFlag(ItemFlag::IsBorder),
			.in_brush = editor.brush != nullptr,
			.in_doodad_brush = editor.doodad_brush != nullptr,
		};
	}

	std::string GroupLabel(std::span<const uint16_t> group) {
		if (group.size() == 1) {
			return std::format("{}", group.front());
		}
		return std::format("{} - {}  ({} items)", group.front(), group.back(), group.size());
	}

	constexpr ServerItemId kFirstRealItem = 100; // below: meta items

} // namespace

CandidatePanel::CandidatePanel(wxWindow* parent, Callbacks callbacks_) :
	wxPanel(parent),
	callbacks(std::move(callbacks_)) {
	auto* box = new wxStaticBoxSizer(wxVERTICAL, this, "Candidates");
	wxWindow* host = box->GetStaticBox();
	const int gap = Theme::Grid(1);

	pool_choice = new wxChoice(host, wxID_ANY);
	for (const BrushCreator::Pool pool : BrushCreator::AllPools()) {
		pool_choice->Append(wxstr(BrushCreator::Label(pool)));
	}
	pool_choice->SetSelection(0);
	pool_choice->SetToolTip("Unregistered borders: items drawn like borders that no <border> uses.\nUnassigned grounds: ground items no ground brush uses.");
	pool_choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { OnPoolChanged(); });
	box->Add(pool_choice, wxSizerFlags().Expand().Border(wxALL, gap));

	group_list = new wxListBox(host, wxID_ANY, wxDefaultPosition, wxSize(-1, Theme::Grid(35)));
	group_list->SetToolTip("Runs of consecutive item ids: new borders and grounds are usually added to a client together.");
	group_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { ShowSelectedGroup(); });
	box->Add(group_list, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, gap));

	grid = new CandidateItemGrid(host);
	grid->SetMinSize(wxSize(-1, Theme::Grid(45)));
	grid->on_pick = [this](uint16_t id) {
		if (callbacks.pick) {
			callbacks.pick(id, pick_to_ground->GetValue() ? PickTarget::Ground : PickTarget::Border);
		}
	};
	box->Add(grid, wxSizerFlags(1).Expand().Border(wxALL, gap));

	box->Add(new wxStaticText(host, wxID_ANY, "Clicking an item:"), wxSizerFlags().Border(wxLEFT | wxRIGHT, gap));
	pick_to_border = new wxRadioButton(host, wxID_ANY, "fills the selected border edge", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
	pick_to_ground = new wxRadioButton(host, wxID_ANY, "adds it to the ground brush");
	box->Add(pick_to_border, wxSizerFlags().Border(wxLEFT | wxRIGHT, gap));
	box->Add(pick_to_ground, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, gap));

	auto* group_buttons = new wxBoxSizer(wxHORIZONTAL);
	auto* as_border = new wxButton(host, wxID_ANY, "Group as border");
	as_border->SetToolTip("Fills the 12 edges with the group's first 12 items in the order n, e, s, w, corners, diagonals.");
	as_border->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (const auto group = SelectedGroup(); !group.empty() && callbacks.group_as_border) {
			callbacks.group_as_border(group);
		}
	});
	auto* as_ground = new wxButton(host, wxID_ANY, "Group as ground");
	as_ground->SetToolTip("Replaces the ground items with the group: the first item gets the main chance.");
	as_ground->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		if (const auto group = SelectedGroup(); !group.empty() && callbacks.group_as_ground) {
			callbacks.group_as_ground(group);
		}
	});
	group_buttons->Add(as_border, wxSizerFlags(1).Border(wxRIGHT, gap));
	group_buttons->Add(as_ground, wxSizerFlags(1));
	box->Add(group_buttons, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
	RefreshCandidates();
}

void CandidatePanel::RefreshCandidates() {
	const auto pools = BrushCreator::AllPools();
	const int selection = pool_choice->GetSelection();
	const BrushCreator::Pool pool = selection >= 0 && static_cast<size_t>(selection) < pools.size() ? pools[static_cast<size_t>(selection)] : pools.front();

	std::vector<uint16_t> ids;
	for (const ServerItemId id : g_item_definitions.allIds()) {
		if (id < kFirstRealItem) {
			continue;
		}
		if (const auto facts = FactsOf(id); facts && BrushCreator::InPool(pool, *facts)) {
			ids.push_back(facts->id);
		}
	}
	groups = BrushCreator::GroupConsecutive(std::move(ids));

	group_list->Freeze();
	group_list->Clear();
	for (const auto& group : groups) {
		group_list->Append(wxstr(GroupLabel(group)));
	}
	group_list->Thaw();
	if (!groups.empty()) {
		group_list->SetSelection(0);
	}
	ShowSelectedGroup();
}

void CandidatePanel::ClearSpriteCache() {
	grid->ClearCache();
}

void CandidatePanel::OnPoolChanged() {
	RefreshCandidates();
	// Border pieces usually go into the border, grounds into the ground brush.
	const bool borders = BrushCreator::AllPools()[static_cast<size_t>(std::max(pool_choice->GetSelection(), 0))] == BrushCreator::Pool::UnregisteredBorders;
	pick_to_border->SetValue(borders);
	pick_to_ground->SetValue(!borders);
}

std::span<const uint16_t> CandidatePanel::SelectedGroup() const {
	const int index = group_list->GetSelection();
	if (index == wxNOT_FOUND || static_cast<size_t>(index) >= groups.size()) {
		return {};
	}
	return groups[static_cast<size_t>(index)];
}

void CandidatePanel::ShowSelectedGroup() {
	grid->SetItems(SelectedGroup());
}
