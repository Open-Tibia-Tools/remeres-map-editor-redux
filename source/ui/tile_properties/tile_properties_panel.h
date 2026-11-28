//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_TILE_PROPERTIES_PANEL_H_
#define RME_UI_TILE_PROPERTIES_PANEL_H_

#include <wx/wx.h>
#include <wx/panel.h>

class Tile;
class Map;
class Item;
class Editor;
class BrowseFieldList;
class SpawnCreaturePanel;
class MapFlagsPanel;
class wxCollapsibleHeaderCtrl;
class wxScrolledWindow;
class ItemPropertyPanel;
class ContainerPropertyPanel;
class DepotPropertyPanel;
class TeleportPropertyPanel;
class DoorPropertyPanel;
class SpawnPropertyPanel;
class CreaturePropertyPanel;

// The Tile Properties inspector: one scrolling column with three collapsible sections.
// - Tile: position, map flags, spawn and creature.
// - Contents: search box and the item stack (BrowseFieldList).
// - Properties: the form of the selected item, spawn or creature.
class TilePropertiesPanel : public wxPanel {
public:
	TilePropertiesPanel(wxWindow* parent);
	virtual ~TilePropertiesPanel();

	void SetTile(Tile* tile, Map* map);
	void SelectItem(Item* item);
	void OnItemSelected(Item* item);
	void OnSpawnSelected();
	void OnCreatureSelected();
	void UpdateFromEditor(Editor* editor);
	void HideAllPropertyPanels();

protected:
	// Adds a collapsible section header and body to the column. A body with a proportion takes
	// the column's free height when the pane is taller than its content.
	wxCollapsibleHeaderCtrl* AddSection(wxSizer* sizer, const wxString& title, wxWindow* body, int proportion = 0);
	// Re-lays the column out after a section or a form changed size.
	void RelayoutColumn();

	wxScrolledWindow* scroll = nullptr;
	wxPanel* tile_body = nullptr;
	wxPanel* properties_body = nullptr;
	wxBoxSizer* properties_sizer = nullptr;

	wxStaticText* position_label = nullptr;
	BrowseFieldList* browse_field_list;
	SpawnCreaturePanel* spawn_creature_panel;
	MapFlagsPanel* map_flags_panel;
	ItemPropertyPanel* item_property_panel;
	ContainerPropertyPanel* container_property_panel;
	DepotPropertyPanel* depot_property_panel;
	TeleportPropertyPanel* teleport_property_panel;
	DoorPropertyPanel* door_property_panel;
	SpawnPropertyPanel* spawn_property_panel;
	CreaturePropertyPanel* creature_property_panel;
	wxStaticText* placeholder_text;

	Tile* current_tile;
	Map* current_map;
};

#endif
