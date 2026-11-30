//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/chance_item_list.h"

#include "item_definitions/core/item_definition_store.h"
#include "ui/theme.h"
#include "util/common.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <optional>

namespace {

	enum class ItemColumn : unsigned int {
		Id,
		Name,
		Chance,
	};

	constexpr unsigned int Column(ItemColumn column) noexcept {
		return static_cast<unsigned int>(column);
	}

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

ChanceItemList::ChanceItemList(wxWindow* parent, std::function<void()> on_change_) :
	wxDataViewListCtrl(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, Theme::Grid(45)), wxDV_ROW_LINES | wxDV_SINGLE),
	on_change(std::move(on_change_)) {
	AppendTextColumn("Item", wxDATAVIEW_CELL_INERT, Theme::Grid(18));
	AppendTextColumn("Name", wxDATAVIEW_CELL_INERT, Theme::Grid(42));
	AppendTextColumn("Chance", wxDATAVIEW_CELL_EDITABLE, Theme::Grid(18));
	SetToolTip("Double-click a chance to edit it. Each item is placed with its chance out of the total.");
	Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, [this](wxDataViewEvent&) {
		if (on_change) {
			on_change();
		}
	});
}

void ChanceItemList::AppendRow(uint16_t id, int chance) {
	AppendTextRow(id, std::format("{}", chance));
}

void ChanceItemList::SetRows(std::span<const Row> rows) {
	DeleteAllItems();
	for (const Row& row : rows) {
		AppendTextRow(row.id, row.chance);
	}
}

std::vector<ChanceItemList::Row> ChanceItemList::Rows() const {
	std::vector<Row> rows;
	for (unsigned int row = 0; row < CountRows(); ++row) {
		if (const std::optional<uint16_t> id = ParseId(GetTextValue(row, Column(ItemColumn::Id)))) {
			rows.push_back({ *id, nstr(GetTextValue(row, Column(ItemColumn::Chance))) });
		}
	}
	return rows;
}

bool ChanceItemList::Contains(uint16_t id) const {
	for (unsigned int row = 0; row < CountRows(); ++row) {
		if (ParseId(GetTextValue(row, Column(ItemColumn::Id))) == id) {
			return true;
		}
	}
	return false;
}

size_t ChanceItemList::CountRows() const {
	// wxDataViewListCtrl counts rows as int but addresses them as unsigned int.
	return static_cast<size_t>(std::max(GetItemCount(), 0));
}

bool ChanceItemList::RemoveSelected() {
	const int row = GetSelectedRow();
	if (row == wxNOT_FOUND) {
		return false;
	}
	DeleteItem(static_cast<unsigned int>(row));
	return true;
}

void ChanceItemList::AppendTextRow(uint16_t id, const std::string& chance) {
	wxString item_name;
	if (const auto definition = g_item_definitions.get(id)) {
		item_name = wxstr(definition.name());
	}
	wxVector<wxVariant> row;
	row.push_back(wxVariant(wxstr(std::format("{}", id))));
	row.push_back(wxVariant(item_name));
	row.push_back(wxVariant(wxstr(chance)));
	AppendItem(row);
}
