//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_ITEM_PROPERTY_PANEL_H_
#define RME_UI_ITEM_PROPERTY_PANEL_H_

#include "ui/tile_properties/custom_property_panel.h"
#include "map/position.h"
#include "editor/operations/inspector_targets.h"
#include "ui/tile_properties/count_field_edit.h"
#include <wx/spinctrl.h>
#include <wx/textctrl.h>
#include <wx/choice.h>
#include <wx/sizer.h>

class NumberTextCtrl;

class ItemPropertyPanel : public CustomPropertyPanel {
public:
	ItemPropertyPanel(wxWindow* parent);
	virtual ~ItemPropertyPanel();

	void SetItem(Item* item, Tile* tile, Map* map) override;
	// Several places at once (all items of one kind in a multi-tile selection). Shows Action ID,
	// Unique ID and the count; a value the targets do not share shows as an empty "mixed" field.
	// An edit is written to every target in one undoable action, only for the fields typed in.
	void SetTargets(Item* sample, std::vector<InspectorItemTarget> targets, Map* map);

	void OnCountChange(wxSpinEvent& event);
	// Commits typed action/unique ids that were not applied yet (see CommitIds).
	void CommitPendingEdits() {
		CommitIds();
		CommitCount();
	}
	void OnSplashTypeChange(wxCommandEvent& event);
	void OnTextChange(wxEvent& event);

protected:
	// Action and unique id are typed and committed together on Enter or when a field loses
	// focus, after the same range check the property dialogs use; a value out of range shows
	// an error under the fields and is not written.
	void CommitIds();
	// The panel keeps its item after the selection, the editor or the map changed, and a focus
	// change can arrive after the tile was freed: only touch the item while it is still on the
	// live tile at its position on the current editor's map.
	bool IsCurrentItemLive() const;

	Item* current_item;
	Tile* current_tile;
	Map* current_map;
	Position current_position;

	// Several targets (SetTargets) instead of one item on one tile.
	bool IsMulti() const {
		return !targets.empty();
	}
	bool AreTargetsLive() const;
	// NumberTextCtrl writes its last value into an empty field when it loses focus; a "mixed"
	// field that was not typed in is emptied again right after.
	void KeepMixedEmpty(NumberTextCtrl* field);
	// A typed count is written on Enter or focus loss (one item or every target), not per keystroke.
	void CommitCount();
	// One item: writes `value` as its count (no action when it already has it).
	void ApplySingleCount(int value);

	NumberTextCtrl* action_id_field = nullptr;
	NumberTextCtrl* unique_id_field = nullptr;
	wxStaticText* id_error_label = nullptr;
	// Per field, so an untouched "mixed" field is never written.
	bool action_id_edited = false;
	bool unique_id_edited = false;
	bool action_id_mixed = false;
	bool unique_id_mixed = false;
	CountFieldEdit count_edit;
	std::vector<InspectorItemTarget> targets;

	wxStaticBoxSizer* count_sizer;
	wxSpinCtrl* count_spin;
	wxChoice* splash_type_choice;

	wxStaticBoxSizer* text_sizer;
	wxTextCtrl* text_ctrl;
	wxStaticText* item_info_label = nullptr;
};


#endif
