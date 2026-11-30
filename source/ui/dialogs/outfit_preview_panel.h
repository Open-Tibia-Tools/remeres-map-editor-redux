#ifndef RME_UI_DIALOGS_OUTFIT_PREVIEW_PANEL_H_
#define RME_UI_DIALOGS_OUTFIT_PREVIEW_PANEL_H_

#include "app/main.h"
#include "game/outfit.h"
#include "ui/controls/outfit_view.h"

// The large outfit preview of the outfit chooser: click or scroll to turn it.
class OutfitPreviewPanel : public OutfitView {
public:
	OutfitPreviewPanel(wxWindow* parent, const Outfit& outfit);

private:
	void OnMouse(wxMouseEvent& event);
	void OnWheel(wxMouseEvent& event);
	void Turn(int steps);

	int preview_direction; // 0, 1, 2, 3 (South, East, North, West)
};

#endif
