//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "map/tile_operations.h"
#include "app/main.h"
#include "ui/tile_properties/tile_properties_panel.h"
#include "editor/editor.h"
#include "map/map.h"
#include "map/tile.h"
#include "game/item.h"
#include "ui/tile_properties/browse_field_list.h"
#include "ui/tile_properties/spawn_creature_panel.h"
#include "ui/tile_properties/map_flags_panel.h"
#include "ui/tile_properties/item_property_panel.h"
#include "ui/tile_properties/container_property_panel.h"
#include "ui/tile_properties/depot_property_panel.h"
#include "ui/tile_properties/teleport_property_panel.h"
#include "ui/tile_properties/door_property_panel.h"
#include "ui/tile_properties/spawn_property_panel.h"
#include "ui/tile_properties/creature_property_panel.h"
#include "map/tile.h"
#include "game/spawn.h"
#include "game/creature.h"

#include <wx/collheaderctrl.h>
#include <wx/scrolwin.h>

TilePropertiesPanel::TilePropertiesPanel(wxWindow* parent) :
	wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize),
	current_tile(nullptr),
	current_map(nullptr) {

	scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
	scroll->SetScrollRate(0, FromDIP(10));
	wxBoxSizer* column = new wxBoxSizer(wxVERTICAL);

	// Tile: position, map flags, spawn and creature.
	tile_body = new wxPanel(scroll);
	wxBoxSizer* tile_sizer = new wxBoxSizer(wxVERTICAL);
	position_label = new wxStaticText(tile_body, wxID_ANY, "No tile selected");
	position_label->SetFont(position_label->GetFont().Bold());
	tile_sizer->Add(position_label, wxSizerFlags(0).Expand().Border(wxALL, FromDIP(4)));
	map_flags_panel = new MapFlagsPanel(tile_body);
	tile_sizer->Add(map_flags_panel, wxSizerFlags(0).Expand().Border(wxALL, FromDIP(2)));
	spawn_creature_panel = new SpawnCreaturePanel(tile_body);
	spawn_creature_panel->SetOnSpawnSelectedCallback([this]() {
		OnSpawnSelected();
	});
	spawn_creature_panel->SetOnCreatureSelectedCallback([this]() {
		OnCreatureSelected();
	});
	tile_sizer->Add(spawn_creature_panel, wxSizerFlags(0).Expand().Border(wxALL, FromDIP(2)));
	tile_body->SetSizer(tile_sizer);
	AddSection(column, "Tile", tile_body);

	// Contents: search box and the item stack.
	browse_field_list = new BrowseFieldList(scroll);
	browse_field_list->SetOnItemSelectedCallback([this](Item* item) {
		OnItemSelected(item);
	});
	// Clicking the list moves focus only after the click was handled: commit typed ids first,
	// or switching rows would reload the form and drop them.
	browse_field_list->SetOnBeforeInputCallback([this]() {
		const std::initializer_list<ItemPropertyPanel*> forms { item_property_panel, container_property_panel, depot_property_panel, teleport_property_panel, door_property_panel };
		for (ItemPropertyPanel* panel : forms) {
			if (panel && panel->IsShown()) {
				panel->CommitPendingEdits();
			}
		}
	});
	AddSection(column, "Contents", browse_field_list, 1);

	// Properties: the form of the selected entry.
	properties_body = new wxPanel(scroll);
	properties_sizer = new wxBoxSizer(wxVERTICAL);
	item_property_panel = new ItemPropertyPanel(properties_body);
	properties_sizer->Add(item_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	container_property_panel = new ContainerPropertyPanel(properties_body);
	properties_sizer->Add(container_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	depot_property_panel = new DepotPropertyPanel(properties_body);
	properties_sizer->Add(depot_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	teleport_property_panel = new TeleportPropertyPanel(properties_body);
	properties_sizer->Add(teleport_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	door_property_panel = new DoorPropertyPanel(properties_body);
	properties_sizer->Add(door_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	spawn_property_panel = new SpawnPropertyPanel(properties_body);
	properties_sizer->Add(spawn_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	creature_property_panel = new CreaturePropertyPanel(properties_body);
	properties_sizer->Add(creature_property_panel, wxSizerFlags(0).Expand().Border(wxALL, 2));
	placeholder_text = new wxStaticText(properties_body, wxID_ANY, "Select an item to view properties");
	properties_sizer->Add(placeholder_text, wxSizerFlags(0).Center().Border(wxALL, FromDIP(10)));
	properties_body->SetSizer(properties_sizer);
	AddSection(column, "Properties", properties_body);

	scroll->SetSizer(column);

	HideAllPropertyPanels();
	placeholder_text->Show();

	wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);
	main_sizer->Add(scroll, wxSizerFlags(1).Expand());
	SetSizer(main_sizer);
	RelayoutColumn();
}

wxCollapsibleHeaderCtrl* TilePropertiesPanel::AddSection(wxSizer* sizer, const wxString& title, wxWindow* body, int proportion) {
	auto* header = new wxCollapsibleHeaderCtrl(scroll, wxID_ANY, title);
	sizer->Add(header, wxSizerFlags(0).Expand().Border(wxLEFT | wxRIGHT | wxTOP, FromDIP(2)));
	sizer->Add(body, wxSizerFlags(proportion).Expand().Border(wxALL, FromDIP(2)));
	header->Bind(wxEVT_COLLAPSIBLEHEADER_CHANGED, [this, header, body](wxCommandEvent&) {
		body->Show(!header->IsCollapsed());
		RelayoutColumn();
	});
	return header;
}

void TilePropertiesPanel::RelayoutColumn() {
	properties_body->Layout();
	tile_body->Layout();
	scroll->Layout();
	scroll->FitInside();
	Layout();
}

TilePropertiesPanel::~TilePropertiesPanel() {
}

void TilePropertiesPanel::SetTile(Tile* tile, Map* map) {
	current_tile = tile;
	current_map = map;

	browse_field_list->SetTile(tile, map);
	spawn_creature_panel->SetTile(tile);
	map_flags_panel->SetTile(tile, map);

	if (tile) {
		position_label->SetLabelText(wxstr(std::format("Position: {}, {}, {}", tile->getX(), tile->getY(), tile->getZ())));
	} else {
		position_label->SetLabelText("No tile selected");
		HideAllPropertyPanels();
		placeholder_text->Show();
	}
	RelayoutColumn();
}

void TilePropertiesPanel::SelectItem(Item* item) {
	if (browse_field_list) {
		browse_field_list->SelectItem(item);
	}
	OnItemSelected(item);
}

void TilePropertiesPanel::OnItemSelected(Item* item) {
	HideAllPropertyPanels(); // Use centralized hiding

	if (item) {
		if (item->asDepot()) {
			depot_property_panel->SetItem(item, current_tile, current_map);
			depot_property_panel->Show();
		} else if (item->asTeleport()) {
			teleport_property_panel->SetItem(item, current_tile, current_map);
			teleport_property_panel->Show();
		} else if (item->asDoor()) {
			door_property_panel->SetItem(item, current_tile, current_map);
			door_property_panel->Show();
		} else if (item->asContainer()) {
			container_property_panel->SetItem(item, current_tile, current_map);
			container_property_panel->Show();
		} else {
			item_property_panel->SetItem(item, current_tile, current_map);
			item_property_panel->Show();
		}
	} else {
		placeholder_text->Show();
	}
	RelayoutColumn();
}

void TilePropertiesPanel::OnSpawnSelected() {
	HideAllPropertyPanels();

	if (current_tile && current_tile->spawn) {
		spawn_property_panel->SetSpawn(current_tile->spawn.get(), current_tile, current_map);
		spawn_property_panel->Show();
	} else {
		placeholder_text->Show();
	}
	RelayoutColumn();
}

void TilePropertiesPanel::OnCreatureSelected() {
	HideAllPropertyPanels();

	if (current_tile && current_tile->creature) {
		creature_property_panel->SetCreature(current_tile->creature.get(), current_tile, current_map);
		creature_property_panel->Show();
	} else {
		placeholder_text->Show();
	}
	RelayoutColumn();
}

void TilePropertiesPanel::HideAllPropertyPanels() {
	item_property_panel->Hide();
	container_property_panel->Hide();
	depot_property_panel->Hide();
	teleport_property_panel->Hide();
	door_property_panel->Hide();
	spawn_property_panel->Hide();
	creature_property_panel->Hide();
	placeholder_text->Hide();
}

void TilePropertiesPanel::UpdateFromEditor(Editor* editor) {
	if (!editor) {
		return;
	}

	if (editor->selection.size() == 1) {
		Tile* tile = editor->selection.getSelectedTile();
		SetTile(tile, &editor->map);

		if (tile) {
			ItemVector items = TileOperations::getSelectedItems(tile);
			if (!items.empty()) {
				SelectItem(items.front());
			} else if (tile->creature && tile->creature->isSelected()) {
				OnCreatureSelected();
			} else if (tile->spawn && tile->spawn->isSelected()) {
				OnSpawnSelected();
			} else {
				SelectItem(nullptr);
			}
		}
	} else {
		SetTile(nullptr, nullptr);
	}
}
