//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/candidate_panel.h"

#include "brushes/creator/brush_creator_model.h"
#include "brushes/ground/ground_brush.h"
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

#include <array>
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

	bool InBorderlessGroundBrush(const Brush* brush) {
		if (!brush || !brush->is<GroundBrush>()) {
			return false;
		}
		const GroundBrush* ground = brush->as<GroundBrush>();
		return ground->getBorders().empty() && !ground->hasOptionalBorder();
	}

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
			.in_borderless_ground_brush = InBorderlessGroundBrush(editor.brush),
			.unpassable = definition.hasFlag(ItemFlag::Unpassable),
			.blocks_missiles = definition.hasFlag(ItemFlag::BlockMissiles),
		};
	}

	std::string ItemName(uint16_t id) {
		const auto definition = g_item_definitions.get(id);
		return definition ? std::string(definition.name()) : std::string();
	}

	std::string GroupLabel(std::span<const uint16_t> group, BrushCreator::Grouping grouping) {
		if (grouping == BrushCreator::Grouping::Name) {
			std::string name = ItemName(group.front());
			if (name.empty()) {
				name = std::format("Item {}", group.front());
			}
			return group.size() == 1 ? name : std::format("{}  ({} items)", name, group.size());
		}
		if (group.size() == 1) {
			return std::format("{}", group.front());
		}
		return std::format("{} - {}  ({} items)", group.front(), group.back(), group.size());
	}

	// The longest pick text; the label is sized for it.
	constexpr const char* kWallPickText = "Clicking an item adds it to the selected wall alignment.";

	constexpr ServerItemId kFirstRealItem = 100; // below: meta items

	constexpr std::array<BrushCreator::Grouping, 2> kGroupings { BrushCreator::Grouping::ConsecutiveIds, BrushCreator::Grouping::Name };

	std::string_view GroupingLabel(BrushCreator::Grouping grouping) {
		return grouping == BrushCreator::Grouping::Name ? "Group by name" : "Group by consecutive ids";
	}

	template <typename Enum>
	Enum ChoiceValue(const wxChoice* choice, std::span<const Enum> values) {
		const int selection = choice->GetSelection();
		return selection >= 0 && static_cast<size_t>(selection) < values.size() ? values[static_cast<size_t>(selection)] : values.front();
	}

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
	pool_choice->SetToolTip(
		"Unregistered borders: items drawn like borders that no <border> uses.\n"
		"Unassigned grounds: ground items no ground brush uses.\n"
		"Grounds without a border: walkable grounds of a ground brush that has no border yet. They show which\n"
		"grounds need one; build the border from border pieces and add it to that brush in its XML (an item\n"
		"belongs to one brush, so these grounds cannot join a new ground brush).\n"
		"Mountain pieces: grounds and border pieces that block movement and missiles and no brush uses.");
	pool_choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { OnPoolChanged(); });
	box->Add(pool_choice, wxSizerFlags().Expand().Border(wxALL, gap));

	grouping_choice = new wxChoice(host, wxID_ANY);
	for (const BrushCreator::Grouping grouping : kGroupings) {
		grouping_choice->Append(wxstr(GroupingLabel(grouping)));
	}
	grouping_choice->SetSelection(0);
	grouping_choice->SetToolTip(
		"Consecutive ids: new borders and grounds are usually added to a client together.\n"
		"Name: the pieces of one wall or mountain usually share a name.");
	grouping_choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { RefreshCandidates(); });
	box->Add(grouping_choice, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, gap));

	group_list = new wxListBox(host, wxID_ANY, wxDefaultPosition, wxSize(-1, Theme::Grid(35)));
	group_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { ShowSelectedGroup(); });
	box->Add(group_list, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, gap));

	grid = new CandidateItemGrid(host);
	grid->SetMinSize(wxSize(-1, Theme::Grid(45)));
	grid->on_pick = [this](uint16_t id) {
		if (callbacks.pick) {
			callbacks.pick(id, CurrentPickTarget());
		}
	};
	box->Add(grid, wxSizerFlags(1).Expand().Border(wxALL, gap));

	// Sized once for the longest text and never resized: a label that grows with the active page would
	// change the column's width and move the whole window on every page switch.
	pick_label = new wxStaticText(host, wxID_ANY, kWallPickText, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
	box->Add(pick_label, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, gap));
	pick_to_border = new wxRadioButton(host, wxID_ANY, "fills the selected border edge", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
	pick_to_ground = new wxRadioButton(host, wxID_ANY, "adds it to the ground brush");
	box->Add(pick_to_border, wxSizerFlags().Border(wxLEFT | wxRIGHT, gap));
	box->Add(pick_to_ground, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, gap));

	using GroupAction = std::function<void(std::span<const uint16_t>)> Callbacks::*;
	const auto group_button = [this, host](const char* label, const char* tooltip, GroupAction action) {
		auto* button = new wxButton(host, wxID_ANY, label);
		button->SetToolTip(tooltip);
		button->Bind(wxEVT_BUTTON, [this, action](wxCommandEvent&) {
			const auto& callback = callbacks.*action;
			if (const auto group = SelectedGroup(); !group.empty() && callback) {
				callback(group);
			}
		});
		return button;
	};
	auto* group_buttons = new wxGridSizer(2, gap, gap);
	group_buttons->Add(group_button("Group as border", "Places each piece on the edge its sprite shape shows. Pieces whose shape is unreadable or whose edge is already taken fill the free edges and are listed for you to check.", &Callbacks::group_as_border), wxSizerFlags().Expand());
	group_buttons->Add(group_button("Group as ground", "Replaces the ground items with the group: the first item gets the main chance.", &Callbacks::group_as_ground), wxSizerFlags().Expand());
	group_buttons->Add(group_button("Group as doodad", "Replaces the doodad items with the group, each with the same chance.", &Callbacks::group_as_doodad), wxSizerFlags().Expand());
	box->Add(group_buttons, wxSizerFlags().Expand().Border(wxALL, gap));

	SetSizer(box);
	SetPickMode(PickMode::BorderOrGround);
	RefreshCandidates();
}

void CandidatePanel::RefreshCandidates() {
	const BrushCreator::Pool pool = SelectedPool();
	const BrushCreator::Grouping grouping = SelectedGrouping();

	std::vector<uint16_t> ids;
	for (const ServerItemId id : g_item_definitions.allIds()) {
		if (id < kFirstRealItem) {
			continue;
		}
		if (const auto facts = FactsOf(id); facts && BrushCreator::InPool(pool, *facts)) {
			ids.push_back(facts->id);
		}
	}
	if (grouping == BrushCreator::Grouping::Name) {
		std::vector<BrushCreator::NamedItem> named;
		named.reserve(ids.size());
		for (const uint16_t id : ids) {
			named.push_back({ id, ItemName(id) });
		}
		groups = BrushCreator::GroupByName(named);
	} else {
		groups = BrushCreator::GroupConsecutive(std::move(ids));
	}

	group_list->Freeze();
	group_list->Clear();
	for (const auto& group : groups) {
		group_list->Append(wxstr(GroupLabel(group, grouping)));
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

void CandidatePanel::SetPickMode(PickMode mode) {
	pick_mode = mode;
	const bool choose = mode == PickMode::BorderOrGround;
	switch (mode) {
		case PickMode::BorderOrGround:
			pick_label->SetLabel("Clicking an item:");
			break;
		case PickMode::Wall:
			pick_label->SetLabel(kWallPickText);
			break;
		case PickMode::Doodad:
			pick_label->SetLabel("Clicking an item adds it to the doodad brush.");
			break;
	}
	pick_to_border->Show(choose);
	pick_to_ground->Show(choose);
	Layout();
}

void CandidatePanel::OnPoolChanged() {
	RefreshCandidates();
	// Border pieces usually go into the border, grounds into the ground brush.
	const bool borders = SelectedPool() == BrushCreator::Pool::UnregisteredBorders;
	pick_to_border->SetValue(borders);
	pick_to_ground->SetValue(!borders);
}

BrushCreator::Pool CandidatePanel::SelectedPool() const {
	return ChoiceValue<BrushCreator::Pool>(pool_choice, BrushCreator::AllPools());
}

BrushCreator::Grouping CandidatePanel::SelectedGrouping() const {
	return ChoiceValue<BrushCreator::Grouping>(grouping_choice, kGroupings);
}

std::span<const uint16_t> CandidatePanel::SelectedGroup() const {
	const int index = group_list->GetSelection();
	if (index == wxNOT_FOUND || static_cast<size_t>(index) >= groups.size()) {
		return {};
	}
	return groups[static_cast<size_t>(index)];
}

CandidatePanel::PickTarget CandidatePanel::CurrentPickTarget() const {
	switch (pick_mode) {
		case PickMode::Wall:
			return PickTarget::Wall;
		case PickMode::Doodad:
			return PickTarget::Doodad;
		case PickMode::BorderOrGround:
			break;
	}
	return pick_to_ground->GetValue() ? PickTarget::Ground : PickTarget::Border;
}

void CandidatePanel::ShowSelectedGroup() {
	grid->SetItems(SelectedGroup());
}
