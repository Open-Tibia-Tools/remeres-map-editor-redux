//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_CHANCE_ITEM_LIST_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_CHANCE_ITEM_LIST_H_

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include <wx/dataview.h>

// Brush Creator: the items of a brush (or of one wall alignment) with an editable chance each. The
// chance stays text, so the model reports what is not a whole number (BrushCreator::ParseChance).
class ChanceItemList : public wxDataViewListCtrl {
public:
	struct Row {
		uint16_t id = 0;
		std::string chance;
	};

	// `on_change` runs after the author edits a chance; the list's own calls do not run it.
	ChanceItemList(wxWindow* parent, std::function<void()> on_change);

	void AppendRow(uint16_t id, int chance);
	void SetRows(std::span<const Row> rows);
	[[nodiscard]] std::vector<Row> Rows() const;
	[[nodiscard]] bool Contains(uint16_t id) const;
	[[nodiscard]] size_t CountRows() const;
	// Removes the selected row; returns false when none is selected.
	bool RemoveSelected();

private:
	void AppendTextRow(uint16_t id, const std::string& chance);

	std::function<void()> on_change;
};

#endif
