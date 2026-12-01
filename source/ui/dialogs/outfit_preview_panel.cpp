#include "ui/dialogs/outfit_preview_panel.h"

#include <array>

namespace {
	const int PREVIEW_SIZE = 192;
	// Hero scale: the outfit fills most of the preview, with a small margin.
	constexpr float kPreviewFill = 0.9f;
	constexpr std::array<Direction, 4> kTurnOrder { SOUTH, EAST, NORTH, WEST };
}

OutfitPreviewPanel::OutfitPreviewPanel(wxWindow* parent, const Outfit& outfit) :
	OutfitView(parent, wxSize(PREVIEW_SIZE, PREVIEW_SIZE), wxBORDER_NONE),
	preview_direction(0) {
	SetOutfit(outfit);
	SetFillRatio(kPreviewFill);
	Bind(wxEVT_LEFT_DOWN, &OutfitPreviewPanel::OnMouse, this);
	Bind(wxEVT_MOUSEWHEEL, &OutfitPreviewPanel::OnWheel, this);
	SetCursor(wxCursor(wxCURSOR_HAND));
	SetToolTip("Click or scroll to rotate character");
}

void OutfitPreviewPanel::Turn(int steps) {
	preview_direction = (preview_direction + steps + 4) % 4;
	SetDirection(kTurnOrder[preview_direction]);
}

void OutfitPreviewPanel::OnMouse(wxMouseEvent& WXUNUSED(event)) {
	Turn(1);
}

void OutfitPreviewPanel::OnWheel(wxMouseEvent& event) {
	Turn(event.GetWheelRotation() > 0 ? 1 : -1);
}
