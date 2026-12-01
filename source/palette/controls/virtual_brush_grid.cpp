#include "app/settings.h"
#include "app/main.h"
#include "brushes/brush.h"
#include "palette/controls/virtual_brush_grid.h"
#include "palette/palette_window.h"
#include "palette/panels/brush_palette_panel.h"
#include "ui/gui.h"
#include "rendering/core/graphics.h"

#include <nanovg.h>

#include "rendering/indicators/indicator_drawing_utils.h"
#include "ui/find_item_window_model.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/wall/wall_brush.h"
#include "item_definitions/core/item_decay.h"
#include "item_definitions/core/item_definition_store.h"

#include <algorithm>
#include <unordered_set>

namespace {
	static constexpr int TIMER_INTERVAL = 16;
	static constexpr float INTER_THRESHOLD = 0.01f;
	static constexpr float INTER_FACTOR = 0.2f;

	std::vector<VirtualBrushGrid*>& LiveGrids() {
		static std::vector<VirtualBrushGrid*> grids;
		return grids;
	}

	// Whether BrushDecayState reads the brush's items through getRelatedItems (into the reused buffer).
	bool DecayUsesRelatedItems(const Brush& brush) {
		return !brush.is<RAWBrush>() && !brush.is<GroundBrush>() && !brush.is<WallBrush>();
	}

	// The decay state to flag on a brush cell: the worst one over the brush's own items. Grounds
	// and walls also report their border and door items through getRelatedItems; those belong to
	// other brushes, so only the ground tiles and wall pieces count for them. `related` is a
	// buffer reused across cells and frames, sized by RefreshBrushList, so painting does not allocate.
	ItemDecayState BrushDecayState(Brush& brush, std::vector<uint16_t>& related) {
		ItemDecayState state = ItemDecayState::Permanent;
		const auto add = [&state](uint32_t item_id) {
			if (item_id != 0) {
				state = WorstItemDecayState(state, g_item_definitions.get(item_id).decayState());
			}
		};
		if (brush.is<RAWBrush>()) {
			add(brush.as<RAWBrush>()->getItemID());
		} else if (brush.is<GroundBrush>()) {
			for (const auto& block : brush.as<GroundBrush>()->getBorderItems()) {
				add(block.id);
			}
		} else if (brush.is<WallBrush>()) {
			const WallBrushItems& wall_items = brush.as<WallBrush>()->items;
			for (int alignment = 0; alignment < WallBrushItems::WALL_ALIGNMENT_COUNT; ++alignment) {
				for (const auto& item : wall_items.getWallNode(alignment).items) {
					add(item.id);
				}
			}
		} else if (DecayUsesRelatedItems(brush)) {
			related.clear();
			brush.getRelatedItems(related);
			for (const uint16_t item_id : related) {
				add(item_id);
			}
		}
		return state;
	}
}

void VirtualBrushGrid::RefreshAllGrids() {
	for (VirtualBrushGrid* grid : LiveGrids()) {
		grid->Refresh();
	}
}

VirtualBrushGrid::VirtualBrushGrid(wxWindow* parent, const DynamicTilesetDefinition* _tileset, int iconSizePx) :
	NanoVGCanvas(parent, wxID_ANY, wxVSCROLL | wxWANTS_CHARS),
	BrushBoxInterface(_tileset),
	icon_size_px(std::clamp(iconSizePx, 32, 128)),
	selected_index(-1),
	hover_index(-1),
	columns(1),
	item_size(0),
	m_tilesetSizeWatch(_tileset ? _tileset->size() : 0),
	m_display_brushes(),
	m_animTimer(this) {

	m_indicatorDogEar = g_settings.getBoolean(Config::PALETTE_INDICATOR_DOGEAR);
	const int loadedSpacing = g_settings.getInteger(Config::PALETTE_GRID_SPACING);
	m_gridSpacing = (loadedSpacing == 2 || loadedSpacing == 6) ? loadedSpacing : 4;

	item_size = rme::ui::grid::CellWidth(icon_size_px);

	Bind(wxEVT_LEFT_DOWN, &VirtualBrushGrid::OnMouseDown, this);
	Bind(wxEVT_MOTION, &VirtualBrushGrid::OnMotion, this);
	Bind(wxEVT_SIZE, &VirtualBrushGrid::OnSize, this);
	Bind(wxEVT_SHOW, &VirtualBrushGrid::OnShow, this);
	Bind(wxEVT_TIMER, &VirtualBrushGrid::OnTimer, this);

	RefreshBrushList();
	UpdateLayout();
	LiveGrids().push_back(this);
}

VirtualBrushGrid::~VirtualBrushGrid() {
	std::erase(LiveGrids(), this);
}

void VirtualBrushGrid::SetDisplayMode(DisplayMode mode) {
	if (display_mode != mode) {
		display_mode = mode;
		m_labelCache.Clear();
		UpdateLayout();
		Refresh();
	}
}

void VirtualBrushGrid::RefreshBrushList() {
	m_tilesetSizeWatch.Rebuilt(tileset ? tileset->size() : 0);
	m_labelCache.Clear();
	Brush* selectedBrush = GetSelectedBrush();
	m_display_brushes.clear();

	static const std::vector<Brush*> s_emptyBrushes;
	const std::vector<Brush*>& sourceBrushes = m_hasOverrideBrushes ? m_overrideBrushes : (tileset ? tileset->brushes : s_emptyBrushes);

	std::vector<Brush*> uniqueSource;
	uniqueSource.reserve(sourceBrushes.size());
	std::unordered_set<const Brush*> seen;
	for (Brush* b : sourceBrushes) {
		if (b && seen.insert(b).second) {
			uniqueSource.push_back(b);
		}
	}

	if (!m_filterQuery.empty()) {
		m_display_brushes = FilterBrushesWithAdvancedFinder(uniqueSource, m_filterQuery);
		if (m_hasSort) {
			ApplySort();
		}
	} else {
		m_display_brushes = std::move(uniqueSource);
		if (m_hasSort) {
			ApplySort();
		}
	}

	selected_index = -1;
	if (selectedBrush) {
		for (size_t i = 0; i < m_display_brushes.size(); ++i) {
			if (m_display_brushes[i] == selectedBrush) {
				selected_index = static_cast<int>(i);
				break;
			}
		}
	}

	// The decay lookup fills one buffer per painted cell; size it here for the largest brush of the
	// new list (also after brushes were reloaded, which rebuilds the list), so painting never grows it.
	std::size_t largest = 0;
	for (Brush* brush : m_display_brushes) {
		if (brush && DecayUsesRelatedItems(*brush)) {
			m_decayRelatedItems.clear();
			brush->getRelatedItems(m_decayRelatedItems);
			largest = std::max(largest, m_decayRelatedItems.size());
		}
	}
	m_decayRelatedItems.clear();
	m_decayRelatedItems.reserve(largest);
}

void VirtualBrushGrid::ApplySort() {
	if (!m_hasSort) {
		return;
	}

	auto compare = [this](const Brush* a, const Brush* b) {
		if (!a && !b) return false;
		if (!a) return false;
		if (!b) return true;

		if (m_sortKey == TilesetSortKey::ID) {
			uint32_t idA = GetBrushSortID(a);
			uint32_t idB = GetBrushSortID(b);
			if (idA != idB) {
				return m_sortDir == TilesetSortDirection::Ascending ? (idA < idB) : (idA > idB);
			}
			int cmp = wxStricmp(wxstr(a->getName()), wxstr(b->getName()));
			if (cmp != 0) {
				return m_sortDir == TilesetSortDirection::Ascending ? (cmp < 0) : (cmp > 0);
			}
		} else {
			std::string nameA = a->getName();
			std::string nameB = b->getName();
			int cmp = wxStricmp(wxstr(nameA), wxstr(nameB));
			if (cmp != 0) {
				return m_sortDir == TilesetSortDirection::Ascending ? (cmp < 0) : (cmp > 0);
			}
			uint32_t idA = GetBrushSortID(a);
			uint32_t idB = GetBrushSortID(b);
			if (idA != idB) {
				return m_sortDir == TilesetSortDirection::Ascending ? (idA < idB) : (idA > idB);
			}
		}
		return false;
	};

	std::stable_sort(m_display_brushes.begin(), m_display_brushes.end(), compare);
}

void VirtualBrushGrid::SetSort(TilesetSortKey key, TilesetSortDirection dir) {
	m_sortKey = key;
	m_sortDir = dir;
	m_hasSort = true;
	RefreshBrushList();
	UpdateLayout();
	Refresh();
}

void VirtualBrushGrid::ClearSort() {
	m_hasSort = false;
	RefreshBrushList();
	UpdateLayout();
	Refresh();
}

void VirtualBrushGrid::SetShowLabels(bool show) {
	if (m_showLabels != show) {
		m_showLabels = show;
		m_labelCache.Clear();
		UpdateLayout();
		Refresh();
	}
}

void VirtualBrushGrid::SetTileSize(int sizePx) {
	sizePx = std::clamp(sizePx, 32, 128);
	if (icon_size_px != sizePx) {
		icon_size_px = sizePx;
		item_size = rme::ui::grid::CellWidth(icon_size_px);
		m_labelCache.Clear();
		UpdateLayout();
		Refresh();
	}
}

void VirtualBrushGrid::SetFilterQuery(const std::string& query, const std::vector<Brush*>* overrideSource) {
	bool filterChanged = (m_filterQuery != query) || (m_hasOverrideBrushes != (overrideSource != nullptr));
	m_filterQuery = query;
	if (overrideSource) {
		m_overrideBrushes = *overrideSource;
		m_hasOverrideBrushes = true;
	} else {
		m_overrideBrushes.clear();
		m_hasOverrideBrushes = false;
	}
	RefreshBrushList();
	if (filterChanged) {
		SetScrollPosition(0);
	}
	UpdateLayout();
	Refresh();
}

void VirtualBrushGrid::UpdateLayout() {
	int width = GetClientSize().x;
	if (width <= 0) {
		width = 200; // Default
	}

	const int padding = m_gridSpacing;
	int totalItems = static_cast<int>(m_display_brushes.size());
	if (display_mode == DisplayMode::List) {
		columns = 1;
		int rowHeight = rme::ui::grid::kListRowHeight;
		int contentHeight = totalItems > 0 ? (padding + totalItems * (rowHeight + padding)) : 0;
		UpdateScrollbar(contentHeight);
	} else {
		int cellWidth = item_size;
		int cellHeight = rme::ui::grid::CellHeight(icon_size_px, m_showLabels);
		columns = std::max(1, (width - padding) / (cellWidth + padding));
		int rows = (totalItems + columns - 1) / columns;
		int contentHeight = rows * (cellHeight + padding) + padding;
		UpdateScrollbar(contentHeight);
	}
}

wxSize VirtualBrushGrid::DoGetBestClientSize() const {
	return FromDIP(wxSize(200, 300));
}

void VirtualBrushGrid::OnNanoVGPaint(NVGcontext* vg, int width, int height) {
	if (m_pendingScrollToSelected) {
		m_pendingScrollToSelected = false;
		// First paint after the page became visible: finish the deferred scroll
		// outside of painting and draw again.
		CallAfter([this]() {
			UpdateLayout();
			EnsureSelectedVisible(); // repaints itself if it scrolls
		});
	}

	// A tileset that gained or lost brushes is rebuilt after this paint, which still draws the
	// current list (its brushes stay loaded), so painting never rebuilds the list or its buffers.
	if (!m_hasOverrideBrushes && m_tilesetSizeWatch.NeedsRebuild(tileset ? tileset->size() : 0)) {
		CallAfter([this]() {
			RefreshBrushList();
			UpdateLayout();
			Refresh();
		});
	}

	// Calculate visible range
	int scrollPos = GetScrollPosition();
	int rowStep = (display_mode == DisplayMode::List)
		? (rme::ui::grid::kListRowHeight + m_gridSpacing)
		: (rme::ui::grid::CellHeight(icon_size_px, m_showLabels) + m_gridSpacing);
	int startRow = std::max(0, (scrollPos - m_gridSpacing) / rowStep);
	int endRow = (scrollPos + height - m_gridSpacing + rowStep - 1) / rowStep + 1;

	int startIdx = startRow * columns;
	int endIdx = std::min(static_cast<int>(m_display_brushes.size()), endRow * columns);

	m_paintDecayMarkers = g_settings.getBoolean(Config::PALETTE_INDICATOR_DECAY);

	// Draw visible items
	for (int i = startIdx; i < endIdx; ++i) {
		DrawBrushItem(vg, i, GetItemRect(i));
	}
}

void VirtualBrushGrid::DrawBrushItem(NVGcontext* vg, int i, const wxRect& rect) {
	Brush* brush = (i < static_cast<int>(m_display_brushes.size())) ? m_display_brushes[i] : nullptr;
	if (!brush) {
		return;
	}

	const bool selected = (i == selected_index);
	const bool hovered = (i == hover_index);
	const bool listMode = display_mode == DisplayMode::List;

	const wxRect drawn = rme::ui::grid::DrawCardChrome(vg, rect, selected, hovered, hover_anim, m_showLabels && !listMode);

	const int iconSize = listMode ? rme::ui::grid::kIconSizeBase : icon_size_px;
	const wxRect iconRect = listMode
		? wxRect(drawn.x + rme::ui::grid::kIconOffset, drawn.y + rme::ui::grid::kIconOffset, iconSize, iconSize)
		: rme::ui::grid::IconRect(drawn, iconSize);

	int texture = 0;
	const auto badge = rme::rendering::TechnicalItemRegistry::GetBrushIndicatorType(brush);
	if (badge == rme::rendering::TileIndicatorType::None) {
		if (Sprite* sprite = brush->getSprite()) {
			texture = GetOrCreateSpriteTexture(vg, sprite);
		} else {
			const int lookId = brush->getLookID();
			if (lookId < 0) {
				texture = GetOrCreateEditorIconTexture(vg, lookId);
			} else if (lookId > 0) {
				if (Sprite* sprite = g_gui.gfx.getSprite(lookId)) {
					texture = GetOrCreateSpriteTexture(vg, sprite);
				}
			}
		}
	}
	rme::ui::grid::DrawCellIcon(vg, iconRect, texture, badge);

	if (m_indicatorDogEar) {
		const bool isLightTheme = (Theme::Get(Theme::Role::Surface).Red() > 128);
		const NVGcolor catNVG = rme::ui::grid::GetStandardCategoryColor(brush);
		rme::ui::grid::DrawDogEarBadge(vg, iconRect, catNVG);
	}

	if (m_paintDecayMarkers) {
		const ItemDecayState decay = BrushDecayState(*brush, m_decayRelatedItems);
		if (decay != ItemDecayState::Permanent) {
			rme::ui::grid::DrawDecayBadge(vg, iconRect, decay);
		}
	}

	if (listMode) {
		rme::ui::grid::DrawListLabel(vg, drawn, wxstr(brush->getName()));
	} else if (m_showLabels) {
		rme::ui::grid::DrawCellLabel(vg, drawn, wxstr(brush->getName()), selected, m_labelCache);
	}
}

wxRect VirtualBrushGrid::GetItemRect(int index) const {
	const int padding = m_gridSpacing;
	if (display_mode == DisplayMode::List) {
		int width = std::max(1, GetClientSize().x - 2 * padding);
		int rowHeight = rme::ui::grid::kListRowHeight;
		return wxRect(padding, padding + index * (rowHeight + padding), width, rowHeight);
	} else {
		int row = index / columns;
		int col = index % columns;
		int cellWidth = item_size;
		int cellHeight = rme::ui::grid::CellHeight(icon_size_px, m_showLabels);

		return wxRect(
			padding + col * (cellWidth + padding),
			padding + row * (cellHeight + padding),
			cellWidth,
			cellHeight
		);
	}
}

int VirtualBrushGrid::HitTest(int x, int y) const {
	const int padding = m_gridSpacing;
	int scrollPos = GetScrollPosition();
	int realY = y + scrollPos;
	int realX = x;
	int totalItems = static_cast<int>(m_display_brushes.size());

	if (display_mode == DisplayMode::List) {
		if (realY < padding) {
			return -1;
		}
		int rowHeight = rme::ui::grid::kListRowHeight;
		int rowStep = rowHeight + padding;
		int row = (realY - padding) / rowStep;
		int offsetInRow = (realY - padding) % rowStep;

		if (offsetInRow >= rowHeight || row < 0 || row >= totalItems) {
			return -1;
		}

		if (realX >= padding && realX <= GetClientSize().x - padding) {
			return row;
		}
		return -1;
	} else {
		if (realX < padding || realY < padding) {
			return -1;
		}

		int cellWidth = item_size;
		int cellHeight = rme::ui::grid::CellHeight(icon_size_px, m_showLabels);

		int col = (realX - padding) / (cellWidth + padding);
		int row = (realY - padding) / (cellHeight + padding);

		if (col < 0 || col >= columns || row < 0) {
			return -1;
		}

		int index = row * columns + col;
		if (index >= 0 && index < totalItems) {
			wxRect rect = GetItemRect(index);
			// Adjust rect to scroll position for contains check
			rect.y -= scrollPos;
			if (rect.Contains(x, y)) {
				return index;
			}
		}
		return -1;
	}
}

void VirtualBrushGrid::OnMouseDown(wxMouseEvent& event) {
	int index = HitTest(event.GetX(), event.GetY());
	if (index != -1) {
		if (m_hasOverrideBrushes && index >= 0 && static_cast<size_t>(index) < m_display_brushes.size()) {
			Brush* clickedBrush = m_display_brushes[index];
			if (clickedBrush) {
				PaletteWindow* pw = nullptr;
				BrushPalettePanel* currentBrushPalettePanel = nullptr;
				wxWindow* w = GetParent();
				while (w) {
					if (!currentBrushPalettePanel) {
						currentBrushPalettePanel = dynamic_cast<BrushPalettePanel*>(w);
					}
					if (!pw) {
						pw = dynamic_cast<PaletteWindow*>(w);
					}
					if (pw && currentBrushPalettePanel) {
						break;
					}
					w = w->GetParent();
				}
				if (pw) {
					std::string preferredPal = currentBrushPalettePanel ? currentBrushPalettePanel->GetName().ToStdString() : "";
					if (pw->JumpToBrush(clickedBrush, preferredPal)) {
						return;
					}
					// JumpToBrush may have rebuilt m_display_brushes before failing.
					if (static_cast<size_t>(index) >= m_display_brushes.size()) {
						return;
					}
				}
			}
		}

		if (index != selected_index) {
			selected_index = index;

			// Notify GUI - find PaletteWindow parent
			wxWindow* w = GetParent();
			while (w) {
				PaletteWindow* pw = dynamic_cast<PaletteWindow*>(w);
				if (pw) {
					g_gui.ActivatePalette(pw);
					break;
				}
				w = w->GetParent();
			}

			g_gui.SelectBrushInternal(m_display_brushes[selected_index]);
			Refresh();
		} else if (selected_index >= 0 && selected_index < static_cast<int>(m_display_brushes.size())) {
			g_gui.FocusCurrentMapCanvas();
		}
	}
}

void VirtualBrushGrid::OnMotion(wxMouseEvent& event) {
	int index = HitTest(event.GetX(), event.GetY());

	if (index != hover_index) {
		hover_index = index;
		if (index != -1) {
			hover_anim = 0.0f; // Reset animation for new target
		}
		if (!m_animTimer.IsRunning()) {
			m_animTimer.Start(TIMER_INTERVAL);
		}
		Refresh();
	} else if (hover_index != -1 && !m_animTimer.IsRunning()) {
		m_animTimer.Start(TIMER_INTERVAL);
	}

	// Tooltip
	if (index >= 0 && static_cast<size_t>(index) < m_display_brushes.size()) {
		Brush* brush = m_display_brushes[index];
		if (brush) {
			wxString tip = wxstr(brush->getName());
			if (GetToolTipText() != tip) {
				SetToolTip(tip);
			}
		}
	} else {
		UnsetToolTip();
	}

	event.Skip();
}

void VirtualBrushGrid::OnTimer(wxTimerEvent& event) {
	float target = (hover_index != -1) ? 1.0f : 0.0f;
	if (std::abs(hover_anim - target) > INTER_THRESHOLD) {
		hover_anim += (target - hover_anim) * INTER_FACTOR;
		Refresh();
	} else {
		hover_anim = target;
		if (hover_index == -1) {
			m_animTimer.Stop();
		}
	}
}

void VirtualBrushGrid::OnSize(wxSizeEvent& event) {
	UpdateLayout();
	if (m_pendingScrollToSelected) {
		EnsureSelectedVisible();
	}
	Refresh();
	event.Skip();
}

void VirtualBrushGrid::OnShow(wxShowEvent& event) {
	if (event.IsShown() && m_pendingScrollToSelected) {
		// Sizers lay the page out after it is shown; scroll once that is done.
		CallAfter([this]() {
			UpdateLayout();
			EnsureSelectedVisible();
		});
	}
	event.Skip();
}

void VirtualBrushGrid::EnsureSelectedVisible() {
	if (selected_index < 0 || selected_index >= static_cast<int>(m_display_brushes.size())) {
		m_pendingScrollToSelected = false;
		return;
	}

	const int clientHeight = GetClientSize().y;
	if (!IsShownOnScreen() || clientHeight <= 0) {
		m_pendingScrollToSelected = true;
		return;
	}
	m_pendingScrollToSelected = false;

	const wxRect rect = GetItemRect(selected_index);
	const int scrollPos = GetScrollPosition();
	if (rect.y < scrollPos) {
		SetScrollPosition(rect.y - rme::ui::grid::kPadding);
	} else if (rect.y + rect.height > scrollPos + clientHeight) {
		SetScrollPosition(rect.y + rect.height - clientHeight + rme::ui::grid::kPadding);
	}
}

void VirtualBrushGrid::SelectFirstBrush() {
	if (!m_display_brushes.empty()) {
		selected_index = 0;
		Refresh();
	}
}

Brush* VirtualBrushGrid::GetSelectedBrush() const {
	if (selected_index >= 0 && selected_index < static_cast<int>(m_display_brushes.size())) {
		return m_display_brushes[selected_index];
	}
	return nullptr;
}

bool VirtualBrushGrid::SelectBrush(const Brush* brush) {
	for (size_t i = 0; i < m_display_brushes.size(); ++i) {
		if (m_display_brushes[i] == brush) {
			selected_index = static_cast<int>(i);

			// The palette page holding this grid may be hidden right now (it is
			// switched to after the brush is found), so its layout can be stale.
			UpdateLayout();
			EnsureSelectedVisible();
			if (!m_pendingScrollToSelected) {
				// Re-check once the page switch and its layout have settled.
				m_pendingScrollToSelected = true;
				CallAfter([this]() {
					UpdateLayout();
					EnsureSelectedVisible();
				});
			}

			Refresh();
			return true;
		}
	}
	selected_index = -1;
	Refresh();
	return false;
}


void VirtualBrushGrid::SetBrushIndicators(bool dogEar) {
	if (m_indicatorDogEar != dogEar) {
		m_indicatorDogEar = dogEar;
		Refresh();
	}
}

void VirtualBrushGrid::SetGridSpacing(int spacingPx) {
	const int validSpacing = (spacingPx == 2 || spacingPx == 6) ? spacingPx : 4;
	if (m_gridSpacing != validSpacing) {
		m_gridSpacing = validSpacing;
		UpdateLayout();
		Refresh();
	}
}
