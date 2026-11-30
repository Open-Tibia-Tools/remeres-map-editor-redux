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
#include "ui/theme.h"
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
#include "ui/tile_properties/tile_inspector_model.h"
#include "ui/gui.h"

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
	position_label->SetFont(Theme::GetFont(9, true));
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
		const std::initializer_list<ItemPropertyPanel*> forms {
			item_property_panel, container_property_panel, depot_property_panel, teleport_property_panel, door_property_panel
		};
		for (ItemPropertyPanel* panel : forms) {
			if (panel && panel->IsShown()) {
				panel->CommitPendingEdits();
			}
		}
	});
	browse_field_list->SetOnGroupSelectedCallback([this](std::optional<std::size_t> group) {
		OnGroupSelected(group);
	});
	browse_field_list->SetOnGroupDeleteCallback([this](std::size_t group) {
		OnGroupDelete(group);
	});
	AddSection(column, "Contents", browse_field_list, 1);

	// Properties: the form of the selected entry.
	properties_body = new wxPanel(scroll);
	properties_sizer = new wxBoxSizer(wxVERTICAL);
	bulk_actions = new wxPanel(properties_body);
	auto* bulk_sizer = new wxBoxSizer(wxHORIZONTAL);
	select_group_button = new wxButton(bulk_actions, wxID_ANY, "Select on map");
	select_group_button->SetToolTip("Make the places of this kind the map selection");
	delete_group_button = new wxButton(bulk_actions, wxID_ANY, "Delete");
	bulk_sizer->Add(select_group_button, wxSizerFlags(0).Border(wxRIGHT, FromDIP(4)));
	bulk_sizer->Add(delete_group_button, wxSizerFlags(0));
	bulk_actions->SetSizer(bulk_sizer);
	properties_sizer->Add(bulk_actions, wxSizerFlags(0).Expand().Border(wxALL, FromDIP(4)));
	select_group_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		OnSelectGroupOnMap();
	});
	delete_group_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		OnGroupDelete(selected_group);
	});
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

	aggregate_timer.SetOwner(this);
	Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
		Editor* editor = g_gui.GetCurrentEditor();
		// Only the editor that asked, and only while it is still the current one (a closed
		// editor is never current, so the pointer is not dereferenced then).
		if (editor && editor == aggregate_editor && editor->selection.size() > 1) {
			ShowAggregate(*editor);
		}
	}, aggregate_timer.GetId());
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
	aggregate_timer.Stop();
}

void TilePropertiesPanel::SetTile(Tile* tile, Map* map) {
	current_tile = tile;
	current_map = map;

	browse_field_list->SetTile(tile, map);
	spawn_creature_panel->SetTile(tile);
	map_flags_panel->SetTile(tile, map);
	placeholder_text->SetLabelText("Select an item to view properties");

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
	bulk_actions->Hide();
	item_property_panel->Hide();
	container_property_panel->Hide();
	depot_property_panel->Hide();
	teleport_property_panel->Hide();
	door_property_panel->Hide();
	spawn_property_panel->Hide();
	creature_property_panel->Hide();
	placeholder_text->Hide();
}

void TilePropertiesPanel::UpdateFromEditor(Editor* editor, bool immediate) {
	if (!editor) {
		return;
	}

	if (editor->selection.size() > 1) {
		// Drop every pointer into the old selection now; the kinds are collected after a pause.
		// While a rebuild is already pending (a drag), the rows are empty: only the count changes.
		const size_t tiles = editor->selection.size();
		if (!aggregate_pending || aggregate_editor != editor) {
			SetTile(nullptr, nullptr);
			group_targets.clear();
			group_ids.clear();
			selected_group.reset();
			aggregate_pending = true;
		}
		aggregate_editor = editor;
		position_label->SetLabelText(wxstr(std::format("Selection: {} tiles", tiles)));
		if (immediate) {
			aggregate_timer.Stop();
			ShowAggregate(*editor);
		} else {
			aggregate_timer.StartOnce(150);
		}
		return;
	}
	aggregate_timer.Stop();
	aggregate_pending = false;
	aggregate_editor = nullptr;
	group_targets.clear();
	group_ids.clear();
	selected_group.reset();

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

void TilePropertiesPanel::RefreshAfterPanelEdit() {
	Editor* editor = g_gui.GetCurrentEditor();
	if (editor && editor->selection.size() > 1) {
		UpdateFromEditor(editor, true);
	}
}

void TilePropertiesPanel::ShowAggregate(Editor& editor) {
	aggregate_pending = false;
	const std::vector<Tile*>& tiles = editor.selection.getTiles();
	current_tile = nullptr;
	current_map = &editor.map;
	HideAllPropertyPanels();
	spawn_creature_panel->SetTile(nullptr);
	group_targets.clear();
	group_ids.clear();
	selected_group.reset();

	if (!TileInspector::CanAggregate(tiles.size())) {
		const std::string text
			= std::format("Selection: {} tiles (too many to list, up to {})", tiles.size(), TileInspector::kMaxAggregateTiles);
		position_label->SetLabelText(wxstr(text));
		map_flags_panel->SetTiles({}, nullptr);
		browse_field_list->ShowAggregate({});
		placeholder_text->SetLabelText("Select fewer tiles to edit them here");
		placeholder_text->Show();
		RelayoutColumn();
		return;
	}
	map_flags_panel->SetTiles(tiles, &editor.map);

	// The selected items of every tile, with their stack row (ground first).
	std::vector<uint32_t> keys;
	std::vector<InspectorItemTarget> entries;
	std::vector<Item*> samples;
	for (Tile* tile : tiles) {
		if (!tile) {
			continue;
		}
		const int ground_rows = tile->ground ? 1 : 0;
		const auto add = [&](Item* item, int stack_row) {
			if (item && item->isSelected()) {
				keys.push_back(item->getID());
				entries.push_back({ tile->getPosition(), stack_row, item->getID() });
				samples.push_back(item);
			}
		};
		add(tile->ground.get(), 0);
		for (size_t i = 0; i < tile->items.size(); ++i) {
			add(tile->items[i].get(), static_cast<int>(i) + ground_rows);
		}
	}

	const auto groups = TileInspector::GroupByKey(keys);
	std::vector<InspectorAggregateRow> rows;
	rows.reserve(groups.size());
	group_targets.reserve(groups.size());
	for (size_t g = 0; g < groups.size(); ++g) {
		std::vector<InspectorItemTarget> targets;
		targets.reserve(groups[g].size());
		for (const size_t index : groups[g]) {
			targets.push_back(entries[index]);
		}
		rows.push_back({ samples[groups[g].front()], groups[g].size(), g });
		group_ids.push_back(keys[groups[g].front()]);
		group_targets.push_back(std::move(targets));
	}

	position_label->SetLabelText(wxstr(TileInspector::SelectionSummary(tiles.size(), entries.size(), groups.size())));
	browse_field_list->ShowAggregate(std::move(rows));

	// Keep the kind that was being edited, so an edit does not lose its place.
	std::optional<std::size_t> restore;
	for (size_t g = 0; g < group_ids.size(); ++g) {
		if (selected_group_id != 0 && group_ids[g] == selected_group_id) {
			restore = g;
			break;
		}
	}
	browse_field_list->SelectGroup(restore);
	OnGroupSelected(restore);
}

void TilePropertiesPanel::OnGroupSelected(std::optional<std::size_t> group) {
	HideAllPropertyPanels();
	if (!group || *group >= group_targets.size() || !current_map) {
		selected_group.reset();
		placeholder_text->SetLabelText("Select an item kind to edit all its places");
		placeholder_text->Show();
		RelayoutColumn();
		return;
	}
	selected_group = group;
	selected_group_id = group_ids[*group];
	const std::vector<InspectorItemTarget>& targets = group_targets[*group];
	Item* sample = InspectorTargets::Resolve(current_map->getTile(targets.front().position), targets.front());
	if (!sample) {
		placeholder_text->Show();
		RelayoutColumn();
		return;
	}
	delete_group_button->SetLabelText(wxstr(std::format("Delete from {} places", targets.size())));
	bulk_actions->Show();
	item_property_panel->SetTargets(sample, targets, current_map);
	item_property_panel->Show();
	RelayoutColumn();
}

void TilePropertiesPanel::OnGroupDelete(std::optional<std::size_t> group) {
	Editor* editor = g_gui.GetCurrentEditor();
	if (!editor || current_map != &editor->map || !group || *group >= group_targets.size()) {
		return;
	}
	// The targets are copied: the action rebuilds this panel.
	const std::vector<InspectorItemTarget> targets = group_targets[*group];
	if (InspectorTargets::Delete(*editor, targets)) {
		RefreshAfterPanelEdit();
	}
}

void TilePropertiesPanel::OnSelectGroupOnMap() {
	Editor* editor = g_gui.GetCurrentEditor();
	if (!editor || current_map != &editor->map || !selected_group || *selected_group >= group_targets.size()) {
		return;
	}
	const std::vector<InspectorItemTarget> targets = group_targets[*selected_group];
	InspectorTargets::Select(*editor, targets);
	// An internal selection session does not notify: rebuild from the new selection now, or the
	// panel would keep editing the old, wider one.
	UpdateFromEditor(editor, true);
	g_gui.RefreshView();
}
