//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_COMMONS_H_
#define RME_PALETTE_COMMONS_H_

#include "app/main.h"

#include "ui/dcbutton.h"
#include "ui/gui_ids.h"
#include "brushes/brush_footprint.h"
#include "ui/controls/item_buttons.h"
#include "palette/palette_icon_settings.h"

class GUI;
class BrushSizePanel;
class BrushPalettePanel;
class PaletteWindow;

// The icon size / list mode all palette pages share, read from and written to the settings.
// The settings are the only copy: pages compare against them when switched in, so a change
// on one page reaches the others. StorePaletteIconSettings does not write the file.
[[nodiscard]] PaletteIconSettings LoadPaletteIconSettings();
void StorePaletteIconSettings(const PaletteIconSettings& settings);

class PalettePanel : public wxPanel {
public:
	PalettePanel(wxWindow* parent, wxWindowID id = wxID_ANY, long style = wxTAB_TRAVERSAL);
	~PalettePanel();

	// Interface
	// Flushes this panel and consequent views will feature reloaded data
	virtual void InvalidateContents();
	// Loads the currently displayed page
	virtual void LoadCurrentContents();
	// Loads all content in this panel
	virtual void LoadAllContents();

	PaletteWindow* GetParentPalette() const;
	virtual wxString GetName() const;

	// Add a tool panel!
	virtual void AddToolPanel(PalettePanel* panel);
	// Sets the style for this toolbar and child toolabrs
	virtual void SetToolbarIconSize(bool large_icons);

	// Select the first brush
	virtual void SelectFirstBrush();
	// Returns the currently selected brush (First brush if panel is not loaded)
	virtual Brush* GetSelectedBrush() const;
	// Returns the currently selected brush size
	virtual int GetSelectedBrushSize() const;
	// Select the brush in the parameter, this only changes the look of the panel
	virtual bool SelectBrush(const Brush* whatbrush);

	// Updates the palette window to use the current brush size
	virtual void OnUpdateBrushSize(BrushShape shape, int size);
	// Called when this page is about to be displayed
	virtual void OnSwitchIn();
	// Called when this page is hidden
	virtual void OnSwitchOut();
	// Called sometimes
	virtual void OnUpdate();
	// When the palette should do a delayed refresh (necessary for multiple palettes)
	void OnRefreshTimer(wxTimerEvent&);

	void RefreshOtherPalettes();

protected:
	using ToolBarList = std::vector<PalettePanel*>;
	ToolBarList tool_bars;
	wxTimer refresh_timer;
	BrushSizeState last_brush_size_state { .shape = BRUSHSHAPE_SQUARE, .size_x = 1, .size_y = 1, .exact = true, .aspect_locked = true };
};

#endif
