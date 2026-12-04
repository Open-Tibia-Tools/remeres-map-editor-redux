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
class GroundEditorPanel;
class wxButton;
class wxStaticText;

// Brush Creator (File > Brush Creator..., issue #1150): finds items that no border or ground brush uses
// yet, lets the author assemble a border and a ground brush from them, and writes both to the client's
// data files. The window composes the three panels, shows what blocks the export, and runs it.
// See docs/editor/brush-creator.md.
class BrushCreatorWindow : public wxDialog {
public:
	explicit BrushCreatorWindow(wxWindow* parent);

private:
	// Brush names and border ids of the loaded data, for the validation.
	void ReadLoadedData();
	[[nodiscard]] BrushCreator::ExportInput CollectInput() const;
	void UpdateProblems();
	void OnExport();
	void ReloadDataFiles();

	std::vector<std::string> loaded_brush_names;
	std::vector<uint32_t> loaded_border_ids;

	CandidatePanel* candidates = nullptr;
	BorderEditorPanel* border = nullptr;
	GroundEditorPanel* ground = nullptr;
	wxStaticText* problems_label = nullptr;
	wxButton* export_button = nullptr;
};

#endif
