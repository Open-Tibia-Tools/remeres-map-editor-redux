//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_TILE_PROPERTIES_PANEL_H_
#define RME_UI_TILE_PROPERTIES_PANEL_H_

#include "editor/operations/inspector_targets.h"

#include <wx/wx.h>
#include <wx/panel.h>
#include <wx/timer.h>

#include <cstdint>
#include <optional>
#include <vector>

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
// With several tiles selected (as in BME) Contents lists the selected items grouped by id, most
// frequent first, the map flags show how many tiles have them, and the form edits every place
// of the picked kind at once.
class TilePropertiesPanel : public wxPanel {
public:
	TilePropertiesPanel(wxWindow* parent);
	virtual ~TilePropertiesPanel();

	void SetTile(Tile* tile, Map* map);
	void SelectItem(Item* item);
	void OnItemSelected(Item* item);
	void OnSpawnSelected();
	void OnCreatureSelected();
	// `immediate`: rebuild a multi-tile view now (after an edit made from this panel) instead of
	// after the pause used while a selection is dragged or the map is being edited.
	void UpdateFromEditor(Editor* editor, bool immediate = false);
	// Called by the forms after they changed several tiles, so the next click lands on fresh rows.
	void RefreshAfterPanelEdit();
	void HideAllPropertyPanels();

protected:
	// Adds a collapsible section header and body to the column. A body with a proportion takes
	// the column's free height when the pane is taller than its content.
	wxCollapsibleHeaderCtrl* AddSection(wxSizer* sizer, const wxString& title, wxWindow* body, int proportion = 0);
	// Re-lays the column out after a section or a form changed size.
	void RelayoutColumn();

	// Several tiles: collects the selection into kinds (after a short pause, so dragging a
	// selection does not rebuild on every mouse move).
	void ShowAggregate(Editor& editor);
	void OnGroupSelected(std::optional<std::size_t> group);
	void OnGroupDelete(std::optional<std::size_t> group);
	void OnSelectGroupOnMap();

	wxTimer aggregate_timer;
	Editor* aggregate_editor = nullptr; // the editor whose selection the timer collects
	bool aggregate_pending = false; // rows already cleared, waiting for the timer
	std::vector<std::vector<InspectorItemTarget>> group_targets;
	std::vector<uint32_t> group_ids;
	std::optional<std::size_t> selected_group;
	uint32_t selected_group_id = 0; // kept across rebuilds, so an edit keeps its kind picked
	wxPanel* bulk_actions = nullptr;
	wxButton* select_group_button = nullptr;
	wxButton* delete_group_button = nullptr;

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
