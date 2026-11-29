//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_GROUND_EDITOR_PANEL_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_GROUND_EDITOR_PANEL_H_

#include "brushes/creator/brush_creator_model.h"

#include <cstdint>
#include <functional>
#include <span>
#include <string>

#include <wx/panel.h>

class wxCheckBox;
class wxChoice;
class wxDataViewListCtrl;
class wxSpinCtrl;
class wxTextCtrl;

// Brush Creator: the ground brush being built (name, z-order, items with editable chances, whether it
// uses the border) and the Terrain tileset it is added to.
class GroundEditorPanel : public wxPanel {
public:
	GroundEditorPanel(wxWindow* parent, std::function<void()> on_change);

	// Adds an item with BrushCreator::ChanceForNewItem; an item already listed is left as it is.
	void AddItem(uint16_t id);
	// Replaces the items with the group (BrushCreator::SuggestVariants) and names an unnamed brush.
	void SetItems(std::span<const uint16_t> group);

	[[nodiscard]] BrushCreator::GroundDraft Draft() const;
	[[nodiscard]] bool ExportEnabled() const;
	// The chosen Terrain tileset; empty for none.
	[[nodiscard]] std::string TerrainTileset() const;

private:
	void AppendRow(uint16_t id, int chance);
	[[nodiscard]] bool Contains(uint16_t id) const;
	// wxDataViewListCtrl counts rows as int but addresses them as unsigned int.
	[[nodiscard]] unsigned int RowCount() const;
	void Changed();

	std::function<void()> on_change;

	wxCheckBox* export_ground = nullptr;
	wxTextCtrl* name = nullptr;
	wxSpinCtrl* z_order = nullptr;
	wxDataViewListCtrl* items = nullptr;
	wxCheckBox* use_border = nullptr;
	wxChoice* tileset_choice = nullptr;
};

#endif
