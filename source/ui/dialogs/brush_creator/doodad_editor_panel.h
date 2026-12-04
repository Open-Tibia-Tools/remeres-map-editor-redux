//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_DOODAD_EDITOR_PANEL_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_DOODAD_EDITOR_PANEL_H_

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

// Brush Creator: the doodad brush being built (name, single items with editable chances, placement
// options, thickness) and the Doodad tileset it is listed in.
class DoodadEditorPanel : public wxPanel {
public:
	DoodadEditorPanel(wxWindow* parent, std::function<void()> on_change);

	// Adds an item with BrushCreator::kDoodadItemChance (an item already listed is left as it is) and
	// turns the export on.
	void AddItem(uint16_t id);
	// Replaces the items with the group (BrushCreator::SuggestDoodadItems), names an unnamed brush and
	// turns the export on.
	void SetItems(std::span<const uint16_t> group);

	[[nodiscard]] BrushCreator::DoodadDraft Draft() const;
	[[nodiscard]] bool ExportEnabled() const;
	[[nodiscard]] BrushCreator::TilesetTarget Tileset() const;
	void SetTilesets(std::span<const std::string> doodad_tilesets);

private:
	void Changed();

	std::function<void()> on_change;

	wxCheckBox* export_doodad = nullptr;
	wxTextCtrl* name = nullptr;
	ChanceItemList* items = nullptr;
	wxCheckBox* draggable = nullptr;
	wxCheckBox* on_blocking = nullptr;
	wxCheckBox* one_size = nullptr;
	wxCheckBox* redo_borders = nullptr;
	wxSpinCtrl* thickness = nullptr;
	wxSpinCtrl* thickness_ceiling = nullptr;
	TilesetTargetChoice* tileset = nullptr;
};

#endif
