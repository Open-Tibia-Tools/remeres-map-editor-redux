//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "map/tile_operations.h"
#include "app/main.h"
#include "ui/tile_properties/map_flags_panel.h"
#include "map/tile.h"
#include "map/map.h"
#include "editor/editor.h"
#include "editor/action.h"
#include "editor/action_queue.h"
#include "ui/gui.h"
#include "ui/tile_properties/tile_inspector_model.h"
#include "ui/tile_properties/tile_properties_panel.h"

#include <array>
#include <string_view>

namespace {

	struct FlagBox {
		std::string_view name;
		uint32_t flag;
	};
	// Same order as the boxes are created.
	constexpr std::array<FlagBox, 4> kFlags { {
		{ "Protection Zone", TILESTATE_PROTECTIONZONE },
		{ "No PvP", TILESTATE_NOPVP },
		{ "No Logout", TILESTATE_NOLOGOUT },
		{ "PvP Zone", TILESTATE_PVPZONE },
	} };

	wxCheckBoxState ToBoxState(TileInspector::FlagState state) {
		switch (state) {
			case TileInspector::FlagState::On:
				return wxCHK_CHECKED;
			case TileInspector::FlagState::Mixed:
				return wxCHK_UNDETERMINED;
			case TileInspector::FlagState::Off:
				break;
		}
		return wxCHK_UNCHECKED;
	}

} // namespace

MapFlagsPanel::MapFlagsPanel(wxWindow* parent) :
	wxPanel(parent, wxID_ANY), current_tile(nullptr), current_map(nullptr) {

	wxStaticBoxSizer* sizer = new wxStaticBoxSizer(wxVERTICAL, this, "Map Flags");

	// Three-state boxes so a flag some selected tiles have shows as mixed; users still only
	// toggle between on and off.
	chk_pz = new wxCheckBox(sizer->GetStaticBox(), wxID_ANY, "Protection Zone", wxDefaultPosition, wxDefaultSize, wxCHK_3STATE);
	chk_nopvp = new wxCheckBox(sizer->GetStaticBox(), wxID_ANY, "No PvP", wxDefaultPosition, wxDefaultSize, wxCHK_3STATE);
	chk_nologout = new wxCheckBox(sizer->GetStaticBox(), wxID_ANY, "No Logout", wxDefaultPosition, wxDefaultSize, wxCHK_3STATE);
	chk_pvpzone = new wxCheckBox(sizer->GetStaticBox(), wxID_ANY, "PvP Zone", wxDefaultPosition, wxDefaultSize, wxCHK_3STATE);

	sizer->Add(chk_pz, wxSizerFlags(0).Left().Border(wxALL, 2));
	sizer->Add(chk_nopvp, wxSizerFlags(0).Left().Border(wxALL, 2));
	sizer->Add(chk_nologout, wxSizerFlags(0).Left().Border(wxALL, 2));
	sizer->Add(chk_pvpzone, wxSizerFlags(0).Left().Border(wxALL, 2));

	SetSizer(sizer);

	chk_pz->Bind(wxEVT_CHECKBOX, &MapFlagsPanel::OnToggleFlag, this);
	chk_nopvp->Bind(wxEVT_CHECKBOX, &MapFlagsPanel::OnToggleFlag, this);
	chk_nologout->Bind(wxEVT_CHECKBOX, &MapFlagsPanel::OnToggleFlag, this);
	chk_pvpzone->Bind(wxEVT_CHECKBOX, &MapFlagsPanel::OnToggleFlag, this);
}

MapFlagsPanel::~MapFlagsPanel() {
}

void MapFlagsPanel::ResetLabels() {
	const std::array<wxCheckBox*, 4> boxes { chk_pz, chk_nopvp, chk_nologout, chk_pvpzone };
	for (size_t i = 0; i < boxes.size(); ++i) {
		boxes[i]->SetLabelText(wxString::FromUTF8(kFlags[i].name.data(), kFlags[i].name.size()));
	}
}

void MapFlagsPanel::SetTiles(const std::vector<Tile*>& tiles, Map* map) {
	current_tile = nullptr;
	current_map = map;
	multi_positions.clear();
	multi_positions.reserve(tiles.size());
	std::array<size_t, 4> counts {};
	for (Tile* tile : tiles) {
		if (!tile) {
			continue;
		}
		multi_positions.push_back(tile->getPosition());
		for (size_t i = 0; i < kFlags.size(); ++i) {
			if (tile->getMapFlags() & kFlags[i].flag) {
				++counts[i];
			}
		}
	}
	const std::array<wxCheckBox*, 4> boxes { chk_pz, chk_nopvp, chk_nologout, chk_pvpzone };
	const size_t total = multi_positions.size();
	multi_mixed.assign(boxes.size(), false);
	for (size_t i = 0; i < boxes.size(); ++i) {
		multi_mixed[i] = TileInspector::FlagStateOf(counts[i], total) == TileInspector::FlagState::Mixed;
		boxes[i]->Set3StateValue(ToBoxState(TileInspector::FlagStateOf(counts[i], total)));
		boxes[i]->SetLabelText(wxstr(TileInspector::FlagLabel(kFlags[i].name, counts[i], total, true)));
		boxes[i]->Enable(total > 0 && map != nullptr);
	}
	Layout();
}

void MapFlagsPanel::SetTile(Tile* tile, Map* map) {
	current_tile = tile;
	current_map = map;
	multi_positions.clear();
	ResetLabels();

	if (tile) {
		chk_pz->SetValue(tile->isPZ());
		chk_nopvp->SetValue(tile->getMapFlags() & TILESTATE_NOPVP);
		chk_nologout->SetValue(tile->getMapFlags() & TILESTATE_NOLOGOUT);
		chk_pvpzone->SetValue(tile->getMapFlags() & TILESTATE_PVPZONE);

		chk_pz->Enable(true);
		chk_nopvp->Enable(true);
		chk_nologout->Enable(true);
		chk_pvpzone->Enable(true);
	} else {
		chk_pz->SetValue(false);
		chk_nopvp->SetValue(false);
		chk_nologout->SetValue(false);
		chk_pvpzone->SetValue(false);

		chk_pz->Enable(false);
		chk_nopvp->Enable(false);
		chk_nologout->Enable(false);
		chk_pvpzone->Enable(false);
	}
}

void MapFlagsPanel::ToggleFlagOnTiles(wxCheckBox* box) {
	Editor* editor = g_gui.GetCurrentEditor();
	if (!editor || current_map != &editor->map) {
		return;
	}
	const std::array<wxCheckBox*, 4> boxes { chk_pz, chk_nopvp, chk_nologout, chk_pvpzone };
	size_t index = 0;
	while (index < boxes.size() && boxes[index] != box) {
		++index;
	}
	if (index == boxes.size()) {
		return;
	}
	// A click on a mixed box sets the flag everywhere (platforms differ in where the click
	// lands); otherwise the box's new value is the new flag state.
	const bool was_mixed = index < multi_mixed.size() && multi_mixed[index];
	if (was_mixed) {
		box->Set3StateValue(wxCHK_CHECKED);
	}
	const bool set = was_mixed || box->Get3StateValue() == wxCHK_CHECKED;
	const uint32_t flag = kFlags[index].flag;

	std::unique_ptr<Action> action;
	for (const Position& position : multi_positions) {
		Tile* tile = editor->map.getTile(position);
		if (!tile || ((tile->getMapFlags() & flag) != 0) == set) {
			continue;
		}
		std::unique_ptr<Tile> copy = TileOperations::deepCopy(tile, editor->map);
		if (set) {
			copy->addMapFlags(flag);
		} else {
			copy->unsetMapFlags(flag);
		}
		if (!action) {
			action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
		}
		action->addChange(std::make_unique<Change>(std::move(copy)));
	}
	if (action) {
		editor->addAction(std::move(action));
		if (g_gui.tile_properties_panel) {
			g_gui.tile_properties_panel->RefreshAfterPanelEdit();
		}
	}
}

void MapFlagsPanel::OnToggleFlag(wxCommandEvent& event) {
	if (!multi_positions.empty()) {
		ToggleFlagOnTiles(dynamic_cast<wxCheckBox*>(event.GetEventObject()));
		return;
	}
	if (!current_tile || !current_map) {
		return;
	}

	Editor* editor = g_gui.GetCurrentEditor();
	if (!editor) {
		return;
	}

	std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(current_tile, *current_map);
	new_tile->setPZ(chk_pz->GetValue());

	if (chk_nopvp->GetValue()) {
		new_tile->addMapFlags(TILESTATE_NOPVP);
	} else {
		new_tile->unsetMapFlags(TILESTATE_NOPVP);
	}

	if (chk_nologout->GetValue()) {
		new_tile->addMapFlags(TILESTATE_NOLOGOUT);
	} else {
		new_tile->unsetMapFlags(TILESTATE_NOLOGOUT);
	}

	if (chk_pvpzone->GetValue()) {
		new_tile->addMapFlags(TILESTATE_PVPZONE);
	} else {
		new_tile->unsetMapFlags(TILESTATE_PVPZONE);
	}

	Tile* old_ptr = new_tile.get();
	std::unique_ptr<Action> action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
	action->addChange(std::make_unique<Change>(std::move(new_tile)));
	editor->addAction(std::move(action));
	current_tile = editor->map.getTile(old_ptr->getPosition());
}
