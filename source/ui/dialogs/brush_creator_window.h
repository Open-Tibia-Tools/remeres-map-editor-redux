//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_WINDOW_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_WINDOW_H_

#include "app/main.h"
#include "brushes/creator/brush_creator_model.h"

#include <array>
#include <cstdint>
#include <vector>

#include <wx/dataview.h>
#include <wx/dialog.h>

class ItemToggleButton;
class CandidateItemGrid;
class wxChoice;
class wxListBox;
class wxCheckBox;
class wxRadioButton;
class wxSpinCtrl;
class wxStaticText;
class wxTextCtrl;

// Brush Creator (File > Brush Creator..., issue #1150): finds items that no border or ground brush uses
// yet, lets the author assemble a border (12 edges) and a ground brush (items and chances) from them,
// and writes both to the client's data files. See docs/editor/brush-creator.md.
class BrushCreatorWindow : public wxDialog {
public:
	explicit BrushCreatorWindow(wxWindow* parent);

private:
	void BuildUI();
	wxWindow* BuildCandidates(wxWindow* parent);
	wxWindow* BuildBorder(wxWindow* parent);
	wxWindow* BuildGround(wxWindow* parent);

	// Candidates
	void RefreshCandidates();
	void OnPoolChanged();
	void OnGroupChanged();
	void OnCandidatePicked(uint16_t id);
	[[nodiscard]] const std::vector<uint16_t>* SelectedGroup() const;

	// Border
	void SelectEdge(size_t index);
	void SetEdge(size_t index, uint16_t id);
	void FillBorderFromGroup();

	// Ground
	void AddGroundItem(uint16_t id, int chance);
	void FillGroundFromGroup();
	void RemoveGroundItem();
	[[nodiscard]] std::vector<BrushCreator::GroundVariant> GroundVariants() const;

	// Export
	[[nodiscard]] BrushCreator::ExportInput CollectInput(std::vector<std::string>& names, std::vector<uint32_t>& border_ids) const;
	void UpdateProblems();
	void OnExport();

	std::vector<std::vector<uint16_t>> groups;

	wxChoice* pool_choice = nullptr;
	wxListBox* group_list = nullptr;
	CandidateItemGrid* candidate_grid = nullptr;
	wxRadioButton* pick_to_border = nullptr;
	wxRadioButton* pick_to_ground = nullptr;

	wxCheckBox* export_border = nullptr;
	BrushCreator::BorderDraft border;
	std::array<ItemToggleButton*, BrushCreator::EdgeCount> edge_buttons {};
	std::array<wxStaticText*, BrushCreator::EdgeCount> edge_ids {};
	size_t selected_edge = 0;

	wxCheckBox* export_ground = nullptr;
	wxTextCtrl* ground_name = nullptr;
	wxSpinCtrl* ground_z_order = nullptr;
	wxDataViewListCtrl* ground_items = nullptr;
	wxCheckBox* ground_use_border = nullptr;
	wxChoice* tileset_choice = nullptr;

	wxStaticText* problems_label = nullptr;
	wxButton* export_button = nullptr;
};

#endif
