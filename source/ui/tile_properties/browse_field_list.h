//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_BROWSE_FIELD_LIST_H_
#define RME_UI_BROWSE_FIELD_LIST_H_

#include "ui/tile_properties/tile_inspector_model.h"

#include <wx/wx.h>
#include <wx/panel.h>

#include <functional>

class Tile;
class Map;
class Item;
class TilePropertiesListBox;
class wxSearchCtrl;

// The "Contents" section of the Tile Properties inspector: a search box and the tile's stack
// (ground first). Each row shows the item, "id · kind" and the count, with inline delete, move up
// and move down actions at its right end. The search hides rows; actions always address the
// item's real stack row.
class BrowseFieldList : public wxPanel {
public:
	BrowseFieldList(wxWindow* parent);
	virtual ~BrowseFieldList();

	void SetTile(Tile* tile, Map* map);
	void SelectItem(Item* item);

	void SetOnItemSelectedCallback(std::function<void(Item*)> cb) {
		on_item_selected_cb = cb;
	}
	// Called before a click or key on the list acts, so the open form can commit typed values.
	void SetOnBeforeInputCallback(std::function<void()> cb);

	void OnItemSelected(wxCommandEvent& event);
	void OnContextMenu(wxContextMenuEvent& event);

protected:
	// Reports the list row to the owner and makes it the editor selection (left click and context menu).
	void ApplyListSelection();
	// Runs an inline row action on a stack row (not a filtered list index).
	void RunRowAction(int stack_row, TileInspector::RowAction action);
	void MoveRow(int stack_row, int direction);
	void OnSearchText(wxCommandEvent& event);

	wxSearchCtrl* search_ctrl = nullptr;
	TilePropertiesListBox* item_list;

	Tile* current_tile;
	Map* current_map;

	std::function<void(Item*)> on_item_selected_cb;
};

#endif
