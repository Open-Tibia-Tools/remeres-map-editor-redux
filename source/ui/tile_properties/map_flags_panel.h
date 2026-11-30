//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_MAP_FLAGS_PANEL_H_
#define RME_UI_MAP_FLAGS_PANEL_H_

#include "map/position.h"

#include <wx/wx.h>
#include <wx/panel.h>

#include <cstdint>
#include <span>
#include <vector>

class Tile;
class Map;

class MapFlagsPanel : public wxPanel {
public:
	MapFlagsPanel(wxWindow* parent);
	virtual ~MapFlagsPanel();

	void SetTile(Tile* tile, Map* map);
	// Several tiles: each box shows "name n/total" and is mixed when only some tiles have the
	// flag. Toggling a box sets or clears that one flag on every tile in one undoable action.
	void SetTiles(std::span<Tile* const> tiles, Map* map);

protected:
	void OnToggleFlag(wxCommandEvent& event);
	void ToggleFlagOnTiles(wxCheckBox* box);
	void ResetLabels();

	wxCheckBox* chk_pz;
	wxCheckBox* chk_nopvp;
	wxCheckBox* chk_nologout;
	wxCheckBox* chk_pvpzone;

	Tile* current_tile;
	Map* current_map;
	std::vector<Position> multi_positions;
	std::vector<bool> multi_mixed; // per box, whether it showed mixed before the click
};

#endif
