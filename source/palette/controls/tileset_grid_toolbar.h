#ifndef RME_PALETTE_CONTROLS_TILESET_GRID_TOOLBAR_H_
#define RME_PALETTE_CONTROLS_TILESET_GRID_TOOLBAR_H_

#include "app/main.h"
#include "util/grid_view_options.h"

#include <wx/panel.h>

#include <functional>
#include <string>

class wxAuiToolBar;
class wxSearchCtrl;

/**
 * @class TilesetGridToolbar
 * @brief Toolbar for grids of tileset icons: sorting, label toggle, icon size
 *        and a search box.
 *
 * The palette tileset grid and the replace tool item grids share this control.
 * It owns only the chrome and the current state; every user change is reported
 * through callbacks so each grid applies it in its own way.
 */
class TilesetGridToolbar : public wxPanel {
public:
	struct Actions {
		/** Sort by the given key and direction (the popup chose the key). */
		std::function<void(TilesetSortKey, TilesetSortDirection)> sort;
		/** Back to the grid's natural order. */
		std::function<void()> clear_sort;
		/** Label toggle under the icons. */
		std::function<void(bool)> show_labels;
		/** Icon render size in pixels (32, 64, 128). */
		std::function<void(int)> icon_size;
		/** List view mode toggle. */
		std::function<void(bool)> list_mode;
		/** Brush indicators toggled (frame, dog-ear). */
		std::function<void(bool /*dogEar*/)> brush_indicators;
		/** Grid spacing in pixels (2, 4, 6). */
		std::function<void(int /*spacingPx*/)> grid_spacing;
		/** Live text typed in the search box. */
		std::function<void(const std::string&)> filter;
		/** Search committed (Enter or the search button). */
		std::function<void()> filter_committed;
		/** Search cleared through the cancel button or Escape. */
		std::function<void()> filter_cleared;
		/** Search box lost focus (used to persist the filter state). */
		std::function<void()> filter_focus_lost;
		/** "Filter all" toggled; only used when with_filter_all is set. */
		std::function<void(bool)> filter_all;
	};

	enum ToolID {
		TOOL_SORT_AZ = wxID_HIGHEST + 7001,
		TOOL_SORT_ZA,
		TOOL_TOGGLE_LABELS,
		TOOL_CHANGE_SIZE,
		TOOL_BRUSH_INDICATORS,
		TOOL_GRID_SPACING,
		TOOL_FILTER_ALL,
		TOOL_DECAY_MARKERS,
	};

	/**
	 * Which tools a toolbar instance shows. Every grid gets the same icons and
	 * behaviour; a pane that has no sorting, or no search box, simply asks for
	 * the parts it uses.
	 */
	enum class Parts : unsigned {
		None = 0,
		Sort = 1u << 0,
		Labels = 1u << 1,
		Size = 1u << 2,
		FilterAll = 1u << 3,
		Search = 1u << 4,
		Indicators = 1u << 5,
		Spacing = 1u << 6,
		// Decay markers on brush cells. A global setting, not part of Standard: only the palettes
		// that draw brushes through VirtualBrushGrid show the toggle.
		DecayMarkers = 1u << 7,
		Standard = Sort | Labels | Size | Indicators | Spacing | Search,
	};

	TilesetGridToolbar(wxWindow* parent, Actions actions, Parts parts = Parts::Standard);

	/** Reflects the current state without invoking the callbacks. */
	void SetState(
		bool show_labels,
		int icon_size,
		bool has_sort,
		TilesetSortKey sort_key,
		TilesetSortDirection sort_dir,
		bool filter_all,
		bool is_list_mode = false
	);
	void SetFilterQuery(const std::string& query);
	std::string GetFilterQuery() const;

	bool GetShowLabels() const {
		return m_showLabels;
	}
	int GetIconSize() const {
		return m_iconSize;
	}
	bool GetFilterAll() const {
		return m_filterAll;
	}
	bool IsListMode() const {
		return m_isListMode;
	}
	void SetListMode(bool listMode);
	void SetIndicatorState(bool dogEar);
	void SetGridSpacing(int spacingPx);
	bool GetIndicatorDogEar() const {
		return m_indicatorDogEar;
	}
	int GetGridSpacing() const {
		return m_gridSpacing;
	}

	void ApplyTheme();
	void FocusSearch();

	wxAuiToolBar* GetToolBar() const {
		return m_toolbar;
	}
	wxSearchCtrl* GetSearchCtrl() const {
		return m_searchCtrl;
	}

	/**
	 * Stacked layout: the tools on one row and the search box below, for the
	 * narrow palette sidebar. The default is a single row.
	 */
	void SetStacked(bool stacked);

private:
	void OnToolClick(wxCommandEvent& event);
	void OnDecayMarkersClick();
	void OnSortButtonClick(TilesetSortDirection dir, int toolId);
	void OnSizeButtonClick(int toolId);
	void OnSpacingButtonClick(int toolId);
	void OnFilterModeButtonClick(int toolId);
	void OnSearchChanged(wxCommandEvent& event);
	void OnSearchCancel(wxCommandEvent& event);
	void OnSearchCancelIfNeeded();
	void ApplySort(TilesetSortKey key, TilesetSortDirection dir);
	void SetIconSize(int sizePx);
	void ApplySearchTheme();

	Actions m_actions;
	Parts m_parts = Parts::Standard;
	wxAuiToolBar* m_toolbar = nullptr;
	wxSearchCtrl* m_searchCtrl = nullptr;
	wxBoxSizer* m_toolbarRow = nullptr;
	wxBoxSizer* m_searchRow = nullptr;
	wxBoxSizer* m_rootSizer = nullptr;

	bool m_showLabels = false;
	int m_iconSize = 32;
	bool m_hasSort = false;
	TilesetSortKey m_sortKey = TilesetSortKey::Name;
	TilesetSortDirection m_sortDir = TilesetSortDirection::Ascending;
	bool m_filterAll = false;
	bool m_isListMode = false;
	bool m_indicatorDogEar = false;
	int m_gridSpacing = 4;
};

// Bit operations on toolbar parts; Has asks whether a set includes a part.
constexpr TilesetGridToolbar::Parts operator|(TilesetGridToolbar::Parts a, TilesetGridToolbar::Parts b) {
	return static_cast<TilesetGridToolbar::Parts>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
constexpr TilesetGridToolbar::Parts operator&(TilesetGridToolbar::Parts a, TilesetGridToolbar::Parts b) {
	return static_cast<TilesetGridToolbar::Parts>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}
constexpr TilesetGridToolbar::Parts operator~(TilesetGridToolbar::Parts a) {
	return static_cast<TilesetGridToolbar::Parts>(~static_cast<unsigned>(a));
}
constexpr bool Has(TilesetGridToolbar::Parts set, TilesetGridToolbar::Parts part) {
	return (set & part) != TilesetGridToolbar::Parts::None;
}

#endif
