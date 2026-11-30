//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_WALL_EDITOR_PANEL_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_WALL_EDITOR_PANEL_H_

#include "brushes/creator/brush_creator_model.h"
#include "ui/dialogs/brush_creator/chance_item_list.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include <wx/panel.h>

class TilesetTargetChoice;
class wxCheckBox;
class wxListBox;
class wxTextCtrl;

// Brush Creator: the wall brush being built. One alignment is selected; a picked candidate is added
// to it. Each alignment keeps its own items with editable chances.
class WallEditorPanel : public wxPanel {
public:
	WallEditorPanel(wxWindow* parent, std::function<void()> on_change);

	// Adds the item to the selected alignment with BrushCreator::ChanceForNewItem (an item already in
	// that alignment is left as it is) and turns the export on.
	void AddToSelectedAlignment(uint16_t id);

	[[nodiscard]] BrushCreator::WallDraft Draft() const;
	[[nodiscard]] bool ExportEnabled() const;
	[[nodiscard]] BrushCreator::TilesetTarget Tileset() const;
	void SetTilesets(std::span<const std::string> terrain_tilesets);

private:
	void SelectAlignment(size_t index);
	// Takes the shown list into `rows` (after the author edited or removed something).
	void StoreShownRows();
	void UpdateAlignmentLabel(size_t index);
	void Changed();

	std::function<void()> on_change;
	std::array<std::vector<ChanceItemList::Row>, BrushCreator::WallAlignmentCount> rows {};
	size_t selected = 0;

	wxCheckBox* export_wall = nullptr;
	wxTextCtrl* name = nullptr;
	wxListBox* alignments = nullptr;
	ChanceItemList* items = nullptr;
	TilesetTargetChoice* tileset = nullptr;
};

#endif
