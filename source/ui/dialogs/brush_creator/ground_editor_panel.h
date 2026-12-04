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

class ChanceItemList;
class TilesetTargetChoice;
class wxCheckBox;
class wxSpinCtrl;
class wxTextCtrl;

// Brush Creator: the ground brush being built (name, z-order, items with editable chances, whether it
// uses the border) and the Terrain tileset it is listed in.
class GroundEditorPanel : public wxPanel {
public:
	GroundEditorPanel(wxWindow* parent, std::function<void()> on_change);

	// Adds an item with BrushCreator::ChanceForNewItem; an item already listed is left as it is.
	void AddItem(uint16_t id);
	// Replaces the items with the group (BrushCreator::SuggestVariants) and names an unnamed brush.
	void SetItems(std::span<const uint16_t> group);

	[[nodiscard]] BrushCreator::GroundDraft Draft() const;
	[[nodiscard]] bool ExportEnabled() const;
	[[nodiscard]] BrushCreator::TilesetTarget Tileset() const;
	void SetTilesets(std::span<const std::string> terrain_tilesets);

private:
	void Changed();

	std::function<void()> on_change;

	wxCheckBox* export_ground = nullptr;
	wxTextCtrl* name = nullptr;
	wxSpinCtrl* z_order = nullptr;
	ChanceItemList* items = nullptr;
	wxCheckBox* use_border = nullptr;
	TilesetTargetChoice* tileset = nullptr;
};

#endif
