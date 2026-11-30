#ifndef RME_PALETTE_PANELS_BRUSH_PALETTE_PANEL_H_
#define RME_PALETTE_PANELS_BRUSH_PALETTE_PANEL_H_

#include "palette/palette_common.h"
#include "palette/panels/brush_panel.h"
#include "app/settings.h"

#include <unordered_map>

class TilesetGridToolbar;

class BrushPalettePanel : public PalettePanel {
public:
	BrushPalettePanel(wxWindow* parent, const DynamicPaletteDefinition& palette, wxWindowID id = wxID_ANY);
	~BrushPalettePanel() override;

	// Interface
	// Flushes this panel and consequent views will feature reloaded data
	void InvalidateContents() override;
	// Loads the currently displayed page
	void LoadCurrentContents() override;
	// Loads all content in this panel
	void LoadAllContents() override;

	wxString GetName() const override;

	// Sets the display type (list or icons)
	void SetListType(BrushListType ltype);
	void SetListType(wxString ltype);

	// Select the first brush
	void SelectFirstBrush() override;
	// Returns the currently selected brush (first brush if panel is not loaded)
	Brush* GetSelectedBrush() const override;
	// Select the brush in the parameter, this only changes the look of the panel
	bool SelectBrush(const Brush* whatbrush) override;

	// Called when this page is displayed
	void OnSwitchIn() override;

	// Event handler for child window
	void OnSwitchingPage(wxChoicebookEvent& event);
	void OnPageChanged(wxChoicebookEvent& event);

	// Toolbar operations
	void SetSort(TilesetSortKey key, TilesetSortDirection dir);
	void ClearSort();
	void SetShowLabels(bool show);
	void SetTileSize(int sizePx);
	void SetDisplayMode(TilesetDisplayMode mode);
	void SetBrushIndicators(bool dogEar);
	void SetGridSpacing(int spacing);
	void ApplyTheme();
	void SetHorizontalLayout(bool horizontal);
	void AttachPaletteChoice(wxChoice* paletteChoice);
	void DetachPaletteChoice();

	// Search and filter operations
	void ResetFilter();
	// Category preset (#1150): every tileset page of this palette shows only the category's brushes.
	void SetCategory(PaletteFilters::Category category);
	bool JumpToTilesetAndBrush(std::string_view tilesetName, const Brush* brush);
	bool SelectTileset(std::string_view tilesetName);
	void ReloadPages();

protected:
	void ApplyFilter();
	/** Commits the current search: persists the filter and selects the first match. */
	void CommitFilter();

	static void EnsureDefaultsLoaded();
	void LoadPaletteFilters();
	void SavePaletteFilters();

	std::string palette_name;
	const DynamicPaletteDefinition* m_paletteDef;
	wxChoicebook* choicebook;
	TilesetGridToolbar* gridToolbar = nullptr;
	wxStaticBoxSizer* ts_sizer = nullptr;
	wxChoice* m_attachedPaletteChoice = nullptr;
	bool m_isHorizontal = false;
	std::string m_filterQuery;
	bool m_filterAll;
	PaletteFilters::Category m_category = PaletteFilters::Category::All;

	TilesetSortKey m_sortKey;
	TilesetSortDirection m_sortDir;
	bool m_hasSort;
	bool m_showLabels;
	int m_tileSize;
	bool m_isListMode = false;
	bool m_indicatorDogEar = false;
	int m_gridSpacing = 4;

	static bool s_defaultIndicatorDogEar;
	static int s_defaultGridSpacing;

	static TilesetSortKey s_defaultSortKey;
	static TilesetSortDirection s_defaultSortDir;
	static bool s_defaultHasSort;
	static bool s_defaultShowLabels;
	static int s_defaultTileSize;
	static bool s_defaultFilterAll;
	static bool s_defaultIsListMode;
	static bool s_defaultsLoaded;

	// No size_panel, it was unused

	std::unordered_map<wxWindow*, Brush*> remembered_brushes;
};

#endif

