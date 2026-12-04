//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_DIALOGS_BRUSH_CREATOR_BORDER_EDITOR_PANEL_H_
#define RME_UI_DIALOGS_BRUSH_CREATOR_BORDER_EDITOR_PANEL_H_

#include "brushes/creator/brush_creator_model.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include <wx/panel.h>

class ItemButton;
class ItemToggleButton;
class wxCheckBox;
class wxStaticText;

// Brush Creator: the 12 edges of the border being built. One edge is selected; a picked candidate
// fills it and the selection moves on, so a run of border pieces is clicked in quickly.
class BorderEditorPanel : public wxPanel {
public:
	BorderEditorPanel(wxWindow* parent, std::function<void()> on_change);

	void AssignToSelectedEdge(uint16_t id);
	// `unsure`: items whose edge was guessed, not read from their shape; listed for the author to check.
	void SetDraft(const BrushCreator::BorderDraft& draft, std::span<const uint16_t> unsure = {});
	// The ground the border is shown around (the ground brush's first item); nullopt for none.
	void SetGroundPreview(std::optional<uint16_t> id);
	[[nodiscard]] const BrushCreator::BorderDraft& Draft() const noexcept {
		return draft;
	}
	[[nodiscard]] bool ExportEnabled() const;

	// The edge buttons point at loaded sprites: detach them before the data files are reloaded and
	// bind them again afterwards (also when the reload failed).
	void DetachSprites();
	void RebindSprites();

private:
	void SelectEdge(size_t index);
	// The author's change to one edge: shown, its guess warning dropped, the owner notified.
	void SetEdge(size_t index, std::optional<uint16_t> id);
	void ShowEdge(size_t index, std::optional<uint16_t> id);
	void ShowUnsureEdges();
	void Notify();

	std::function<void()> on_change;
	BrushCreator::BorderDraft draft;
	size_t selected_edge = 0;
	// Edges whose item was guessed, not read from its shape, until the author changes them.
	std::array<bool, BrushCreator::EdgeCount> unsure_edges {};

	std::optional<uint16_t> ground_id;

	wxCheckBox* export_border = nullptr;
	wxStaticText* unsure_label = nullptr;
	ItemButton* ground_preview = nullptr;
	std::array<ItemToggleButton*, BrushCreator::EdgeCount> edge_buttons {};
	std::array<wxStaticText*, BrushCreator::EdgeCount> edge_ids {};
};

#endif
