//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_TILESET_TARGET_CHOICE_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_TILESET_TARGET_CHOICE_H_

#include "brushes/creator/brush_creator_model.h"

#include <functional>
#include <span>
#include <string>

#include <wx/panel.h>

class wxChoice;
class wxTextCtrl;

// Brush Creator: where an exported brush is listed. "(none)", an existing tileset of the palette, or
// "(new tileset)" with a name typed next to it.
class TilesetTargetChoice : public wxPanel {
public:
	TilesetTargetChoice(wxWindow* parent, BrushCreator::TilesetPalette palette, std::function<void()> on_change);

	// Fills the list; the current choice is kept when it is still there, and a new tileset that now
	// exists (an export created it) becomes that existing one.
	void SetTilesets(std::span<const std::string> names);
	[[nodiscard]] BrushCreator::TilesetTarget Target() const;

private:
	[[nodiscard]] bool NewSelected() const;
	void Changed();

	std::function<void()> on_change;
	wxChoice* choice = nullptr;
	wxTextCtrl* new_name = nullptr;
};

#endif
