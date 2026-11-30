//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "map/tile_operations.h"
#include "app/main.h"
#include "map/tile_stack_rows.h"
#include "ui/tile_properties/browse_field_list.h"
#include "ui/context_menu_item_facts.h"
#include "ui/item_context_actions.h"
#include "ui/item_context_menu_model.h"
#include "ui/item_popup_menu.h"
#include "ui/theme.h"
#include "ui/tile_item_actions.h"
#include "map/tile.h"
#include "map/map.h"
#include "ui/gui.h"
#include "editor/editor.h"
#include "editor/action_queue.h"
#include "util/nanovg_listbox.h"
#include "rendering/core/graphics.h"
#include "rendering/indicators/indicator_drawing_utils.h"
#include <glad/glad.h>
#include <nanovg.h>
#include <wx/srchctrl.h>
#include <array>
#include <format>
#include <string>
#include <vector>

#include "game/complexitem.h"
#include "game/item.h"

namespace {

	constexpr int kIconSize = 32;
	constexpr int kActionSlotWidth = 22;

	NVGcolor ToNvg(const wxColour& colour, int alpha = 255) {
		return nvgRGBA(colour.Red(), colour.Green(), colour.Blue(), static_cast<unsigned char>(alpha));
	}

	TileInspector::ItemKindFacts KindFacts(Item& item) {
		return TileInspector::ItemKindFacts {
			.container = item.asContainer() != nullptr,
			.podium = item.asPodium() != nullptr,
			.depot = item.asDepot() != nullptr,
			.door = item.asDoor() != nullptr,
			.teleport = item.asTeleport() != nullptr,
			.fluid = item.isFluidContainer() || item.isSplash(),
			.text = item.canHoldText(),
			.stackable = item.isStackable(),
			.ground = item.isGroundTile(),
			.border = item.isBorder(),
		};
	}

	void DrawActionGlyph(NVGcontext* vg, TileInspector::RowAction action, float cx, float cy, NVGcolor colour) {
		const float arm = 4.0f;
		nvgBeginPath(vg);
		switch (action) {
			case TileInspector::RowAction::Delete:
				nvgMoveTo(vg, cx - arm, cy - arm);
				nvgLineTo(vg, cx + arm, cy + arm);
				nvgMoveTo(vg, cx + arm, cy - arm);
				nvgLineTo(vg, cx - arm, cy + arm);
				break;
			case TileInspector::RowAction::MoveUp:
				nvgMoveTo(vg, cx - arm, cy + arm * 0.5f);
				nvgLineTo(vg, cx, cy - arm * 0.5f);
				nvgLineTo(vg, cx + arm, cy + arm * 0.5f);
				break;
			case TileInspector::RowAction::MoveDown:
				nvgMoveTo(vg, cx - arm, cy - arm * 0.5f);
				nvgLineTo(vg, cx, cy + arm * 0.5f);
				nvgLineTo(vg, cx + arm, cy - arm * 0.5f);
				break;
			case TileInspector::RowAction::None:
				return;
		}
		nvgStrokeColor(vg, colour);
		nvgStrokeWidth(vg, 1.5f);
		nvgLineCap(vg, NVG_ROUND);
		nvgLineJoin(vg, NVG_ROUND);
		nvgStroke(vg);
	}

	std::string_view ActionTooltip(TileInspector::RowAction action) {
		switch (action) {
			case TileInspector::RowAction::Delete:
				return "Delete item";
			case TileInspector::RowAction::MoveUp:
				return "Move item up in stack";
			case TileInspector::RowAction::MoveDown:
				return "Move item down in stack";
			case TileInspector::RowAction::None:
				break;
		}
		return {};
	}

} // namespace

class TilePropertiesListBox : public NanoVGListBox {
public:
	TilePropertiesListBox(wxWindow* parent, wxWindowID id);
	~TilePropertiesListBox();

	void SetTile(Tile* tile);
	void SetAggregate(std::vector<InspectorAggregateRow> source);
	[[nodiscard]] bool IsAggregate() const {
		return aggregate;
	}
	void SelectGroup(std::optional<std::size_t> group);
	[[nodiscard]] std::optional<std::size_t> GroupAt(int index) const;
	void SetFilter(std::string filter);
	void SelectItem(Item* item);
	void UpdateItems();

	void OnDrawItem(NVGcontext* vg, const wxRect& rect, size_t index) override;
	int OnMeasureItem(size_t index) const override;
	Item* GetItem(size_t index) const;

	// The stack row (ground first) shown at a list index, if any; and the reverse.
	[[nodiscard]] std::optional<int> StackRowAt(int index) const;
	[[nodiscard]] std::optional<int> IndexOfStackRow(int stack_row) const;

	int RowAtClientPoint(const wxPoint& point) const;
	// Client point a context menu for `row` opens at: the left edge of the row, vertically centred.
	wxPoint RowMenuAnchor(int row) const;

	// The key is the stack row, or the group in aggregate mode.
	void SetOnRowAction(std::function<void(int /*key*/, TileInspector::RowAction)> cb) {
		on_row_action = std::move(cb);
	}
	// Runs before a click or key changes anything, so a form can commit what was typed first.
	// Lets pending edits in the form below commit before the list changes its selection.
	void NotifyBeforeInput() {
		if (on_before_input) {
			on_before_input();
		}
	}
	void SetOnBeforeInput(std::function<void()> cb) {
		on_before_input = std::move(cb);
	}

protected:
	struct RowEntry {
		Item* item = nullptr;
		std::optional<int> stack_row; // set in stack mode
		std::optional<std::size_t> group; // set in aggregate mode
		int key = 0; // what row actions address: the stack row, or the group in aggregate mode
		bool can_move_up = false;
		bool can_move_down = false;
		std::string name;
		std::string subtitle;
		std::string count;
	};

	TileInspector::RowAction ActionAtClientPoint(const wxPoint& point, int* index = nullptr) const;
	bool IsActionEnabled(const RowEntry& row, TileInspector::RowAction action) const;
	void OnLeftDown(wxMouseEvent& event);
	void OnMotionTip(wxMouseEvent& event);
	void OnKey(wxKeyEvent& event);

	std::vector<RowEntry> rows;
	Tile* current_tile;
	bool aggregate = false;
	std::vector<InspectorAggregateRow> aggregate_source;
	std::string filter;
	TileInspector::RowAction tip_action = TileInspector::RowAction::None;
	std::function<void(int, TileInspector::RowAction)> on_row_action;
	std::function<void()> on_before_input;
};

TilePropertiesListBox::TilePropertiesListBox(wxWindow* parent, wxWindowID id) :
	NanoVGListBox(parent, id, wxLB_SINGLE), current_tile(nullptr) {
	SetMinSize(FromDIP(wxSize(220, 180)));
	// Bound after the base class, so these run first: an action click must not also select.
	Bind(wxEVT_LEFT_DOWN, &TilePropertiesListBox::OnLeftDown, this);
	Bind(wxEVT_MOTION, &TilePropertiesListBox::OnMotionTip, this);
	Bind(wxEVT_KEY_DOWN, &TilePropertiesListBox::OnKey, this);
}

TilePropertiesListBox::~TilePropertiesListBox() {
}

void TilePropertiesListBox::SetTile(Tile* tile) {
	current_tile = tile;
	aggregate = false;
	aggregate_source.clear();
	UpdateItems();
}

void TilePropertiesListBox::SetAggregate(std::vector<InspectorAggregateRow> source) {
	current_tile = nullptr;
	aggregate = true;
	aggregate_source = std::move(source);
	UpdateItems();
}

void TilePropertiesListBox::SelectGroup(std::optional<std::size_t> group) {
	for (size_t i = 0; i < rows.size(); ++i) {
		if (group && rows[i].group == group) {
			SetSelection(static_cast<int>(i));
			return;
		}
	}
	SetSelection(wxNOT_FOUND);
}

std::optional<std::size_t> TilePropertiesListBox::GroupAt(int index) const {
	return (index >= 0 && static_cast<size_t>(index) < rows.size()) ? rows[index].group : std::nullopt;
}

void TilePropertiesListBox::SetFilter(std::string new_filter) {
	if (filter == new_filter) {
		return;
	}
	Item* selected = GetItem(static_cast<size_t>(std::max(GetSelection(), 0)));
	const bool had_selection = GetSelection() != wxNOT_FOUND;
	filter = std::move(new_filter);
	UpdateItems();
	SelectItem(had_selection ? selected : nullptr);
}

void TilePropertiesListBox::SelectItem(Item* item) {
	for (size_t i = 0; i < rows.size(); ++i) {
		if (item && rows[i].item == item) {
			SetSelection(static_cast<int>(i));
			return;
		}
	}
	SetSelection(wxNOT_FOUND);
}

void TilePropertiesListBox::UpdateItems() {
	rows.clear();
	if (aggregate) {
		rows.reserve(aggregate_source.size());
		for (const InspectorAggregateRow& source : aggregate_source) {
			Item* item = source.sample;
			if (!item) {
				continue;
			}
			const std::string name(item->getName());
			if (!TileInspector::MatchesFilter(filter, item->getID(), name)) {
				continue;
			}
			RowEntry row;
			row.item = item;
			row.group = source.group;
			row.key = static_cast<int>(source.group);
			row.name = name.empty() ? std::string("(unnamed)") : name;
			row.subtitle = TileInspector::RowSubtitle(item->getID(), TileInspector::KindLabel(KindFacts(*item)));
			row.count = std::format("\xC3\x97{}", source.places);
			rows.push_back(std::move(row));
		}
	} else if (current_tile) {
		const bool has_ground = current_tile->ground != nullptr;
		const size_t item_count = current_tile->items.size();
		rows.reserve(TileStackRows::RowCount(has_ground, item_count));
		const auto add = [&](Item* item, int stack_row) {
			if (!item) {
				return;
			}
			const std::string name(item->getName());
			if (!TileInspector::MatchesFilter(filter, item->getID(), name)) {
				return;
			}
			RowEntry row;
			row.item = item;
			row.stack_row = stack_row;
			row.key = stack_row;
			row.can_move_up = TileStackRows::CanMoveUp(stack_row, has_ground, item_count);
			row.can_move_down = TileStackRows::CanMoveDown(stack_row, has_ground, item_count);
			row.name = name.empty() ? std::string("(unnamed)") : name;
			row.subtitle = TileInspector::RowSubtitle(item->getID(), TileInspector::KindLabel(KindFacts(*item)));
			row.count = TileInspector::CountLabel(item->isStackable(), static_cast<uint32_t>(std::max(item->getCount(), 0)));
			rows.push_back(std::move(row));
		};
		int stack_row = 0;
		if (has_ground) {
			add(current_tile->ground.get(), stack_row++);
		}
		for (const auto& item : current_tile->items) {
			add(item.get(), stack_row++);
		}
	}
	SetItemCount(rows.size());
	Refresh();
}

void TilePropertiesListBox::OnDrawItem(NVGcontext* vg, const wxRect& rect, size_t n) {
	if (n >= rows.size()) {
		return;
	}
	const RowEntry& row = rows[n];
	Item* item = row.item;

	const auto tech = rme::rendering::TechnicalItemRegistry::Classify(item->getID(), item->getClientID());
	if (tech != rme::rendering::TileIndicatorType::None) {
		rme::rendering::DrawNanoVGIndicatorBadge(
			vg,
			tech,
			static_cast<float>(rect.x),
			static_cast<float>(rect.y),
			static_cast<float>(kIconSize)
		);
	} else if (Sprite* sprite = g_gui.gfx.getSprite(item->getClientID())) {
		const int tex = GetOrCreateSpriteTexture(vg, sprite);
		if (tex > 0) {
			NVGpaint imgPaint = nvgImagePattern(vg, rect.x, rect.y, kIconSize, kIconSize, 0, tex, 1.0f);
			nvgBeginPath(vg);
			nvgRect(vg, rect.x, rect.y, kIconSize, kIconSize);
			nvgFillPaint(vg, imgPaint);
			nvgFill(vg);
		}
	}

	const bool selected = IsSelected(static_cast<int>(n));
	const NVGcolor ink = ToNvg(Theme::Get(selected ? Theme::Role::TextOnAccent : Theme::Role::Text));
	const NVGcolor faint = selected ? ToNvg(Theme::Get(Theme::Role::TextOnAccent), 190) : ToNvg(Theme::Get(Theme::Role::TextSubtle));

	const float slot = static_cast<float>(FromDIP(kActionSlotWidth));
	const float actions_left = static_cast<float>(rect.GetRight()) - slot * TileInspector::kRowActionSlots;
	const float text_left = static_cast<float>(rect.x + kIconSize + Theme::Grid(2));
	float text_right = actions_left - static_cast<float>(Theme::Grid(1));
	// Row text: the name in body text, the subtitle as a caption.
	const float name_size = Theme::GetFontPixelSize(Theme::kBodyPointSize);
	const float subtitle_size = Theme::GetFontPixelSize(Theme::kCaptionPointSize);

	nvgSave(vg);
	nvgFontFace(vg, "sans");

	if (!row.count.empty()) {
		nvgFontSize(vg, name_size);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, ink);
		nvgText(vg, text_right, rect.y + rect.height / 2.0f, row.count.c_str(), nullptr);
		std::array<float, 4> bounds {};
		nvgTextBounds(vg, 0, 0, row.count.c_str(), nullptr, bounds.data());
		text_right -= (bounds[2] - bounds[0]) + static_cast<float>(Theme::Grid(3)) / 2.0f; // 6 px gap
	}

	nvgIntersectScissor(vg, text_left, static_cast<float>(rect.y), std::max(0.0f, text_right - text_left), static_cast<float>(rect.height));
	nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
	nvgFontSize(vg, name_size);
	nvgFillColor(vg, ink);
	nvgText(vg, text_left, rect.y + rect.height * 0.34f, row.name.c_str(), nullptr);
	nvgFontSize(vg, subtitle_size);
	nvgFillColor(vg, faint);
	nvgText(vg, text_left, rect.y + rect.height * 0.72f, row.subtitle.c_str(), nullptr);
	nvgRestore(vg);

	nvgSave(vg);
	for (const auto action : { TileInspector::RowAction::Delete, TileInspector::RowAction::MoveUp, TileInspector::RowAction::MoveDown }) {
		const int slot_index = TileInspector::RowActionSlot(action).value_or(0); // never None here
		const float cx = static_cast<float>(rect.GetRight()) - slot * (static_cast<float>(slot_index) + 0.5f);
		NVGcolor colour = faint;
		if (!IsActionEnabled(row, action)) {
			colour.a = 0.25f;
		}
		DrawActionGlyph(vg, action, cx, rect.y + rect.height / 2.0f, colour);
	}
	nvgRestore(vg);
}

int TilePropertiesListBox::OnMeasureItem(size_t n) const {
	return FromDIP(kIconSize);
}

Item* TilePropertiesListBox::GetItem(size_t index) const {
	return index < rows.size() ? rows[index].item : nullptr;
}

std::optional<int> TilePropertiesListBox::StackRowAt(int index) const {
	return (index >= 0 && static_cast<size_t>(index) < rows.size()) ? rows[index].stack_row : std::nullopt;
}

std::optional<int> TilePropertiesListBox::IndexOfStackRow(int stack_row) const {
	for (size_t i = 0; i < rows.size(); ++i) {
		if (rows[i].stack_row == stack_row) {
			return static_cast<int>(i);
		}
	}
	return std::nullopt;
}

int TilePropertiesListBox::RowAtClientPoint(const wxPoint& point) const {
	return HitTest(point.x, point.y + GetScrollPosition());
}

wxPoint TilePropertiesListBox::RowMenuAnchor(int row) const {
	const wxRect rect = GetItemRect(row);
	return wxPoint(rect.GetLeft(), rect.GetTop() - GetScrollPosition() + rect.GetHeight() / 2);
}

bool TilePropertiesListBox::IsActionEnabled(const RowEntry& row, TileInspector::RowAction action) const {
	switch (action) {
		case TileInspector::RowAction::Delete:
			return true;
		case TileInspector::RowAction::MoveUp:
			return row.can_move_up;
		case TileInspector::RowAction::MoveDown:
			return row.can_move_down;
		case TileInspector::RowAction::None:
			break;
	}
	return false;
}

TileInspector::RowAction TilePropertiesListBox::ActionAtClientPoint(const wxPoint& point, int* index) const {
	const int row = RowAtClientPoint(point);
	if (index) {
		*index = row;
	}
	if (row < 0 || static_cast<size_t>(row) >= rows.size()) {
		return TileInspector::RowAction::None;
	}
	const wxRect rect = GetItemRect(row);
	return TileInspector::RowActionAt(rect.GetRight() - point.x, FromDIP(kActionSlotWidth));
}

void TilePropertiesListBox::OnLeftDown(wxMouseEvent& event) {
	if (on_before_input) {
		on_before_input(); // may rebuild the rows; they are read only after this
	}
	int index = wxNOT_FOUND;
	const TileInspector::RowAction action = ActionAtClientPoint(event.GetPosition(), &index);
	if (action == TileInspector::RowAction::None) {
		event.Skip();
		return;
	}
	// Disabled actions swallow the click too, so a miss never changes the selection.
	if (IsActionEnabled(rows[index], action) && on_row_action) {
		const int key = rows[index].key;
		on_row_action(key, action); // may rebuild the rows: nothing below touches them
	}
}

// Delete removes the selected row, Alt+Up / Alt+Down move it; other keys go to the list.
void TilePropertiesListBox::OnKey(wxKeyEvent& event) {
	TileInspector::RowAction action = TileInspector::RowAction::None;
	const int key = event.GetKeyCode();
	if (key == WXK_DELETE && !event.HasAnyModifiers()) {
		action = TileInspector::RowAction::Delete;
	} else if (event.GetModifiers() == wxMOD_ALT && key == WXK_UP) {
		action = TileInspector::RowAction::MoveUp;
	} else if (event.GetModifiers() == wxMOD_ALT && key == WXK_DOWN) {
		action = TileInspector::RowAction::MoveDown;
	}
	const int index = GetSelection();
	if (action == TileInspector::RowAction::None || index < 0 || static_cast<size_t>(index) >= rows.size()) {
		event.Skip();
		return;
	}
	if (IsActionEnabled(rows[index], action) && on_row_action) {
		const int key = rows[index].key;
		on_row_action(key, action); // may rebuild the rows: nothing below touches them
	}
}

void TilePropertiesListBox::OnMotionTip(wxMouseEvent& event) {
	const TileInspector::RowAction action = ActionAtClientPoint(event.GetPosition());
	if (action != tip_action) {
		tip_action = action;
		const std::string_view tip = ActionTooltip(action);
		if (tip.empty()) {
			UnsetToolTip();
		} else {
			const std::string_view keys = action == TileInspector::RowAction::Delete ? " (Delete)" : " (Alt+Up / Alt+Down)";
			SetToolTip(wxString::FromUTF8(tip.data(), tip.size()) + wxString::FromUTF8(keys.data(), keys.size()));
		}
	}
	event.Skip();
}

// ----------------------------------------------------------------------------

BrowseFieldList::BrowseFieldList(wxWindow* parent) :
	wxPanel(parent, wxID_ANY), current_tile(nullptr), current_map(nullptr) {

	wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);

	search_ctrl = new wxSearchCtrl(this, wxID_ANY);
	search_ctrl->SetDescriptiveText("Search by name or ID...");
	search_ctrl->ShowCancelButton(true);
	main_sizer->Add(search_ctrl, wxSizerFlags(0).Expand().Border(wxBOTTOM, FromDIP(2)));

	item_list = new TilePropertiesListBox(this, wxID_ANY);
	main_sizer->Add(item_list, wxSizerFlags(1).Expand());

	SetSizer(main_sizer);

	item_list->Bind(wxEVT_LISTBOX, &BrowseFieldList::OnItemSelected, this);
	item_list->Bind(wxEVT_CONTEXT_MENU, &BrowseFieldList::OnContextMenu, this);
	item_list->SetOnRowAction([this](int stack_row, TileInspector::RowAction action) {
		RunRowAction(stack_row, action);
	});
	search_ctrl->Bind(wxEVT_TEXT, &BrowseFieldList::OnSearchText, this);
	search_ctrl->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent&) {
		search_ctrl->ChangeValue(wxEmptyString);
		item_list->SetFilter(std::string());
	});
}

BrowseFieldList::~BrowseFieldList() {
}

void BrowseFieldList::SetOnBeforeInputCallback(std::function<void()> cb) {
	item_list->SetOnBeforeInput(std::move(cb));
}

void BrowseFieldList::SetTile(Tile* tile, Map* map) {
	current_tile = tile;
	current_map = map;
	item_list->SetTile(tile);
}

void BrowseFieldList::ShowAggregate(std::vector<InspectorAggregateRow> rows) {
	current_tile = nullptr;
	item_list->SetAggregate(std::move(rows));
}

void BrowseFieldList::SelectGroup(std::optional<std::size_t> group) {
	item_list->SelectGroup(group);
}

bool BrowseFieldList::IsAggregate() const {
	return item_list->IsAggregate();
}

void BrowseFieldList::SelectItem(Item* item) {
	item_list->SelectItem(item);
}

void BrowseFieldList::OnSearchText(wxCommandEvent& event) {
	item_list->SetFilter(search_ctrl->GetValue().utf8_string());
	event.Skip();
}

void BrowseFieldList::OnItemSelected(wxCommandEvent& event) {
	ApplyListSelection();
	event.Skip(); // Let parent handle property panel swap if needed
}

void BrowseFieldList::ApplyListSelection() {
	const int selection = item_list->GetSelection();
	if (item_list->IsAggregate()) {
		// Picking a kind keeps the map selection: the form then edits all its places.
		if (on_group_selected_cb) {
			on_group_selected_cb(item_list->GroupAt(selection));
		}
		return;
	}
	Item* selected_item = selection != wxNOT_FOUND ? item_list->GetItem(selection) : nullptr;

	if (on_item_selected_cb) {
		on_item_selected_cb(selected_item);
	}

	// Issue #3: Sync selection with the editor. A panel row is one item, so no
	// BORDER_IS_GROUND expansion: the commands act on exactly this row.
	Editor* editor = g_gui.GetCurrentEditor();
	if (editor && current_tile && selected_item) {
		editor->selection.setSingleItem(current_tile, selected_item);
	}
}

void BrowseFieldList::OnContextMenu(wxContextMenuEvent& event) {
	if (item_list->IsAggregate()) {
		return; // the item menu acts on one item; a kind spans many
	}
	// Same as a left click: a typed Action ID or Unique ID is committed before the row changes.
	item_list->NotifyBeforeInput(); // may rebuild the rows; they are read only after this
	Editor* editor = g_gui.GetCurrentEditor();
	if (!editor || !current_tile || current_map != &editor->map) {
		return;
	}

	// A keyboard-opened menu (Shift+F10 / Menu key) has no position and acts on the selected row.
	// List indices differ from stack rows while the search hides rows, so both are mapped first.
	const bool from_keyboard = event.GetPosition() == wxDefaultPosition;
	const wxPoint click_point = from_keyboard ? wxDefaultPosition : item_list->ScreenToClient(event.GetPosition());
	const std::optional<int> hit_row = from_keyboard ? std::nullopt : item_list->StackRowAt(item_list->RowAtClientPoint(click_point));
	const std::optional<int> selected_row = item_list->StackRowAt(item_list->GetSelection());
	const bool has_ground = current_tile->ground != nullptr;
	// TileStackRows takes any out-of-range row, here -1, as no row.
	const auto row = TileStackRows::ContextMenuRow(
		from_keyboard, hit_row.value_or(-1), selected_row.value_or(-1), has_ground, current_tile->items.size()
	);
	if (!row) {
		return;
	}
	const std::optional<int> found_index = item_list->IndexOfStackRow(*row);
	if (!found_index) {
		return;
	}
	const int list_index = *found_index;

	// Same mode switch as a right click on the map, so Copy works from the panel too.
	if (g_gui.IsDrawingMode()) {
		g_gui.SetSelectionMode();
	}

	// The clicked row becomes the editor selection first, so every command works on exactly that item.
	item_list->SetSelection(list_index);
	ApplyListSelection();
	Item* item = item_list->GetItem(list_index);
	if (!current_tile || !item) {
		return;
	}

	const Position position = current_tile->getPosition();
	const wxPoint menu_point = from_keyboard ? item_list->RowMenuAnchor(list_index) : click_point;

	ItemPopupMenu menu;
	menu.Update(ItemContextMenu::Facts { .item = ContextMenu::CollectItemFacts(*item) });
	const int menu_id = item_list->GetPopupMenuSelectionFromUser(menu, menu_point);
	if (menu_id == wxID_NONE || g_gui.GetCurrentEditor() != editor) {
		return;
	}

	ItemContextActions::Execute(menu_id, *editor, position, *row);
	editor->actionQueue->resetTimer();
}

void BrowseFieldList::RunRowAction(int key, TileInspector::RowAction action) {
	if (item_list->IsAggregate()) {
		if (action == TileInspector::RowAction::Delete && on_group_delete_cb) {
			on_group_delete_cb(static_cast<std::size_t>(key));
		}
		return;
	}
	const int stack_row = key;
	switch (action) {
		case TileInspector::RowAction::Delete: {
			Editor* editor = g_gui.GetCurrentEditor();
			if (editor && current_tile && current_map == &editor->map) {
				TileItemActions::DeleteRow(*editor, current_tile, stack_row);
			}
			break;
		}
		case TileInspector::RowAction::MoveUp:
			MoveRow(stack_row, -1);
			break;
		case TileInspector::RowAction::MoveDown:
			MoveRow(stack_row, 1);
			break;
		case TileInspector::RowAction::None:
			break;
	}
}

void BrowseFieldList::MoveRow(int stack_row, int direction) {
	Editor* editor = g_gui.GetCurrentEditor();
	if (!editor || !current_tile || current_map != &editor->map) {
		return;
	}
	const bool has_ground = current_tile->ground != nullptr;
	const size_t item_count = current_tile->items.size();
	const bool allowed = direction < 0 ? TileStackRows::CanMoveUp(stack_row, has_ground, item_count)
									   : TileStackRows::CanMoveDown(stack_row, has_ground, item_count);
	if (!allowed) {
		return;
	}
	const size_t index_in_items = TileStackRows::Resolve(stack_row, has_ground, item_count)->item_index;
	const size_t target = direction < 0 ? index_in_items - 1 : index_in_items + 1;

	std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(current_tile, editor->map);
	std::swap(new_tile->items[index_in_items], new_tile->items[target]);
	// The moved item becomes the only selected one: the row may not have been selected.
	if (new_tile->ground) {
		new_tile->ground->deselect();
	}
	for (const auto& item : new_tile->items) {
		item->deselect();
	}
	new_tile->items[target]->select();

	std::unique_ptr<Action> action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
	action->addChange(std::make_unique<Change>(std::move(new_tile)));
	editor->addAction(std::move(action));
}
