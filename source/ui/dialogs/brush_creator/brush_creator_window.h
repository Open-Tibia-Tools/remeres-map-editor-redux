//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_BRUSH_CREATOR_WINDOW_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_BRUSH_CREATOR_WINDOW_H_

#include "brushes/creator/brush_creator_model.h"

#include <cstdint>
#include <string>
#include <vector>

#include <wx/dialog.h>

class BorderEditorPanel;
class CandidatePanel;
class DoodadEditorPanel;
class GroundEditorPanel;
class WallEditorPanel;
class wxButton;
class wxNotebook;
class wxStaticText;

// Brush Creator (File > Brush Creator..., issue #1150): finds items that no brush uses yet, lets the
// author assemble a border, a ground, a wall and a doodad brush from them, and writes them to the
// client's data files. The window composes the panels (candidates on the left, one notebook page per
// brush kind on the right), routes candidate clicks to the active page, shows what blocks the export,
// and runs it. See docs/editor/brush-creator.md.
class BrushCreatorWindow : public wxDialog {
public:
	explicit BrushCreatorWindow(wxWindow* parent);

private:
	// Brush names, border ids and tileset names of the loaded data, for the validation.
	void ReadLoadedData();
	// Hands the tileset names to the panels' tileset choices.
	void ShowTilesets();
	void OnPageChanged();
	[[nodiscard]] BrushCreator::ExportInput CollectInput() const;
	void UpdateProblems();
	void OnExport();
	void ReloadDataFiles();

	std::vector<std::string> loaded_brush_names;
	std::vector<uint32_t> loaded_border_ids;
	std::vector<std::string> terrain_tilesets;
	std::vector<std::string> doodad_tilesets;

	CandidatePanel* candidates = nullptr;
	wxNotebook* pages = nullptr;
	BorderEditorPanel* border = nullptr;
	GroundEditorPanel* ground = nullptr;
	WallEditorPanel* wall = nullptr;
	DoodadEditorPanel* doodad = nullptr;
	wxStaticText* problems_label = nullptr;
	wxButton* export_button = nullptr;
};

#endif
