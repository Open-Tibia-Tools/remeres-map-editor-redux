//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_CANDIDATE_PANEL_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_CANDIDATE_PANEL_H_

#include "brushes/creator/brush_creator_model.h"

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include <wx/panel.h>

class CandidateItemGrid;
class wxChoice;
class wxListBox;
class wxRadioButton;
class wxStaticText;

// Brush Creator: the candidate pools (items no brush uses yet, or grounds whose brush has no border),
// grouped in runs of consecutive ids or by name. A click on an item or a group button hands it to the
// window.
class CandidatePanel : public wxPanel {
public:
	enum class PickTarget {
		Border,
		Ground,
		Wall,
		Doodad,
	};

	// What a click on an item does; follows the window's active page.
	enum class PickMode {
		BorderOrGround, // the author chooses with the radio buttons
		Wall,
		Doodad,
	};

	struct Callbacks {
		std::function<void(uint16_t id, PickTarget target)> pick;
		std::function<void(std::span<const uint16_t> group)> group_as_border;
		std::function<void(std::span<const uint16_t> group)> group_as_ground;
		std::function<void(std::span<const uint16_t> group)> group_as_doodad;
	};

	CandidatePanel(wxWindow* parent, Callbacks callbacks);

	// Rebuilds the pools from the loaded item data (after the data files were reloaded too).
	void RefreshCandidates();
	// Drops the grid's cached sprites; the reload replaces them.
	void ClearSpriteCache();
	void SetPickMode(PickMode mode);

private:
	void OnPoolChanged();
	void ShowSelectedGroup();
	[[nodiscard]] BrushCreator::Pool SelectedPool() const;
	[[nodiscard]] BrushCreator::Grouping SelectedGrouping() const;
	[[nodiscard]] std::span<const uint16_t> SelectedGroup() const;
	[[nodiscard]] PickTarget CurrentPickTarget() const;

	Callbacks callbacks;
	std::vector<std::vector<uint16_t>> groups;
	PickMode pick_mode = PickMode::BorderOrGround;

	wxChoice* pool_choice = nullptr;
	wxChoice* grouping_choice = nullptr;
	wxListBox* group_list = nullptr;
	CandidateItemGrid* grid = nullptr;
	wxStaticText* pick_label = nullptr;
	wxRadioButton* pick_to_border = nullptr;
	wxRadioButton* pick_to_ground = nullptr;
};

#endif
