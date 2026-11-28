//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_ITEM_PROPERTY_PANEL_H_
#define RME_UI_ITEM_PROPERTY_PANEL_H_

#include "ui/tile_properties/custom_property_panel.h"
#include "map/position.h"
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

	void OnCountChange(wxSpinEvent& event);
	// Commits typed action/unique ids that were not applied yet (see CommitIds).
	void CommitPendingEdits() {
		CommitIds();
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

	NumberTextCtrl* action_id_field = nullptr;
	NumberTextCtrl* unique_id_field = nullptr;
	wxStaticText* id_error_label = nullptr;
	bool ids_edited = false;

	wxStaticBoxSizer* count_sizer;
	wxSpinCtrl* count_spin;
	wxChoice* splash_type_choice;

	wxStaticBoxSizer* text_sizer;
	wxTextCtrl* text_ctrl;
	wxStaticText* item_info_label = nullptr;
};


#endif
