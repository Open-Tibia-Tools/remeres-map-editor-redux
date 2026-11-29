#ifndef RME_PALETTE_CONTROLS_VIRTUAL_BRUSH_GRID_H_
#define RME_PALETTE_CONTROLS_VIRTUAL_BRUSH_GRID_H_

#include "app/main.h"
#include "util/nanovg_canvas.h"
#include "util/grid_cell_renderer.h"
#include "palette/panels/brush_panel.h"

/**
 * @class VirtualBrushGrid
 * @brief High-performance brush grid using NanoVG for GPU-accelerated rendering.
 *
 * This control displays a grid of brush icons with virtual scrolling,
 * supporting thousands of brushes at 60fps. Uses texture caching for
 * efficient sprite rendering.
 */
class VirtualBrushGrid : public NanoVGCanvas, public BrushBoxInterface {
public:
	/**
	 * @brief Constructs a VirtualBrushGrid.
	 * @param parent Parent window
	 * @param _tileset The dynamic tileset containing brushes
	 * @param iconSizePx Icon render size in pixels
	 */
	VirtualBrushGrid(wxWindow* parent, const DynamicTilesetDefinition* _tileset, int iconSizePx);
	~VirtualBrushGrid() override;
	wxWindow* GetSelfWindow() override {
		return this;
	}

	// BrushBoxInterface
	void SelectFirstBrush() override;
	Brush* GetSelectedBrush() const override;
	bool SelectBrush(const Brush* brush) override;

	using DisplayMode = TilesetDisplayMode;

	// Cell metrics live in util/grid_cell_renderer.h so every grid that shows
	// tiles agrees on them.
	void SetDisplayMode(DisplayMode mode) override;

	// Toolbar support
	void SetSort(TilesetSortKey key, TilesetSortDirection dir) override;
	void ClearSort() override;
	void SetShowLabels(bool show) override;
	void SetTileSize(int sizePx) override;
	void SetFilterQuery(const std::string& query, const std::vector<Brush*>* overrideSource = nullptr) override;
	void SetBrushIndicators(bool dogEar);
	void SetGridSpacing(int spacingPx);
	bool GetIndicatorDogEar() const { return m_indicatorDogEar; }
	int GetGridSpacing() const { return m_gridSpacing; }

protected:
	/**
	 * @brief Performs NanoVG rendering of the brush grid.
	 * @param vg NanoVG context
	 * @param width Canvas width
	 * @param height Canvas height
	 */
	void OnNanoVGPaint(NVGcontext* vg, int width, int height) override;

	wxSize DoGetBestClientSize() const override;

	// Event Handlers
	void OnMouseDown(wxMouseEvent& event);
	void OnRightDown(wxMouseEvent& event);
	void OnMotion(wxMouseEvent& event);
	void OnSize(wxSizeEvent& event);
	void OnShow(wxShowEvent& event);

	// Internal helpers
	void UpdateLayout();
	// Scrolls the selected brush into view. When the grid is not on screen yet
	// (its palette page is still being switched to) its size is not final, so
	// the scroll is kept pending and redone once it is shown and sized.
	void EnsureSelectedVisible();
	bool m_pendingScrollToSelected = false;
	void RefreshBrushList();
	void ApplySort();
	int HitTest(int x, int y) const;
	wxRect GetItemRect(int index) const;
	void DrawBrushItem(NVGcontext* vg, int index, const wxRect& rect);

	// Ground border variants (as in BME): a ground brush with variants gets a badge in the bottom
	// right corner of its cell; the badge or a right click opens the variant picker.
	[[nodiscard]] bool HasBorderVariants(int index) const;
	// The badge in client coordinates (scrolling applied).
	[[nodiscard]] wxRect BorderVariantBadgeRect(int index) const;
	// Selects the cell's brush and activates the palette (as a plain click does).
	void SelectIndex(int index);
	void ShowBorderVariantPicker(int index, const wxPoint& screen_position);

	DisplayMode display_mode = DisplayMode::Grid;
	int icon_size_px;
	int selected_index;
	int hover_index;
	int columns;
	int item_size;
	size_t observed_tileset_size;

	std::vector<Brush*> m_display_brushes;
	TilesetSortKey m_sortKey = TilesetSortKey::Name;
	TilesetSortDirection m_sortDir = TilesetSortDirection::Ascending;
	bool m_hasSort = false;
	bool m_showLabels = false;
	std::string m_filterQuery;
	std::vector<Brush*> m_overrideBrushes;
	bool m_hasOverrideBrushes = false;
	bool m_indicatorDogEar = false;
	int m_gridSpacing = rme::ui::grid::kPadding;

	// Optimization: wrapped label cache shared with the item grids.
	rme::ui::grid::LabelCache m_labelCache;

	// Animation state
	wxTimer m_animTimer;
	float hover_anim = 0.0f;
	void OnTimer(wxTimerEvent& event);
};

#endif
