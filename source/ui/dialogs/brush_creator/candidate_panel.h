//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_CANDIDATE_PANEL_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_CANDIDATE_PANEL_H_

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include <wx/panel.h>

class CandidateItemGrid;
class wxChoice;
class wxListBox;
class wxRadioButton;

// Brush Creator: the candidate pools (items no border or ground brush uses), grouped in runs of
// consecutive ids. A click on an item or a group button hands it to the window.
class CandidatePanel : public wxPanel {
public:
	enum class PickTarget {
		Border,
		Ground,
	};

	struct Callbacks {
		std::function<void(uint16_t id, PickTarget target)> pick;
		std::function<void(std::span<const uint16_t> group)> group_as_border;
		std::function<void(std::span<const uint16_t> group)> group_as_ground;
	};

	CandidatePanel(wxWindow* parent, Callbacks callbacks);

	// Rebuilds the pools from the loaded item data (after the data files were reloaded too).
	void RefreshCandidates();
	// Drops the grid's cached sprites; the reload replaces them.
	void ClearSpriteCache();

private:
	void OnPoolChanged();
	void ShowSelectedGroup();
	[[nodiscard]] std::span<const uint16_t> SelectedGroup() const;

	Callbacks callbacks;
	std::vector<std::vector<uint16_t>> groups;

	wxChoice* pool_choice = nullptr;
	wxListBox* group_list = nullptr;
	CandidateItemGrid* grid = nullptr;
	wxRadioButton* pick_to_border = nullptr;
	wxRadioButton* pick_to_ground = nullptr;
};

#endif
