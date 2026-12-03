//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/theme.h"
#include "ui/toolbar/toolbar_layout.h"

void ToolbarLayout::Configure(wxAuiManager* manager, ToolbarRegistry* registry) {
	if (!manager || !registry) {
		return;
	}

	const auto addToolbarPane = [manager](auto* tb, const wxString& pane_name, int position) {
		if (!tb) {
			return;
		}
		wxAuiToolBar* toolbar = tb->GetToolbar();
		Theme::ApplyAuiArtFonts(toolbar);
		manager->AddPane(toolbar, wxAuiPaneInfo().Name(pane_name).ToolbarPane().Top().Row(0).Position(position).Floatable(false));
	};

	// Add panes at top dock row 0 with 0-indexed positions and grippers
	addToolbarPane(registry->GetStandardToolbar(), StandardToolBar::PANE_NAME, 0);
	addToolbarPane(registry->GetSizeToolbar(), SizeToolBar::PANE_NAME, 1);
	addToolbarPane(registry->GetBrushToolbar(), BrushToolBar::PANE_NAME, 2);
	addToolbarPane(registry->GetLightToolbar(), LightToolBar::PANE_NAME, 3);
	addToolbarPane(registry->GetPositionToolbar(), PositionToolBar::PANE_NAME, 4);
}
