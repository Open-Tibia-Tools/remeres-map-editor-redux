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
#include "ui/controls/hover_tip_popup.h"
#include "item_definitions/core/item_definition_store.h"
#include "brushes/carpet/carpet_brush.h"
#include "brushes/creature/creature_brush.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/door/door_brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/house/house_brush.h"
#include "brushes/house/house_exit_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/spawn/spawn_brush.h"
#include "brushes/table/table_brush.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/waypoint/waypoint_brush.h"

#include <algorithm>
#include <unordered_set>

namespace {
	constexpr int kTooltipWatchMs = 250;

	std::string_view BrushKindLabel(const Brush& brush) {
		if (brush.is<RAWBrush>()) {
			return "RAW";
		}
		if (brush.is<GroundBrush>()) {
			return "Ground";
		}
		if (brush.is<WallDecorationBrush>()) {
			return "Wall decoration";
		}
		if (brush.is<WallBrush>()) {
			return "Wall";
		}
		if (brush.is<DoorBrush>()) {
			return "Door";
		}
		if (brush.is<DoodadBrush>()) {
			return "Doodad";
		}
		if (brush.is<CarpetBrush>()) {
			return "Carpet";
		}
		if (brush.is<TableBrush>()) {
			return "Table";
		}
		if (brush.is<CreatureBrush>()) {
			return "Creature";
		}
		if (brush.is<SpawnBrush>()) {
			return "Spawn";
		}
		if (brush.is<HouseBrush>()) {
			return "House";
		}
		if (brush.is<HouseExitBrush>()) {
			return "House exit";
		}
		if (brush.is<WaypointBrush>()) {
			return "Waypoint";
		}
		return {};
	}

	PaletteTooltip::ItemFlagFacts FlagFactsOf(const ItemDefinitionView& definition) {
		return PaletteTooltip::ItemFlagFacts {
			.unpassable = definition.hasFlag(ItemFlag::Unpassable),
			.moveable = definition.hasFlag(ItemFlag::Moveable),
			.pickupable = definition.hasFlag(ItemFlag::Pickupable),
			.stackable = definition.hasFlag(ItemFlag::Stackable),
			.block_missiles = definition.hasFlag(ItemFlag::BlockMissiles),
			.block_pathfinder = definition.hasFlag(ItemFlag::BlockPathfinder),
			.has_elevation = definition.hasFlag(ItemFlag::HasElevation),
			.floor_change = definition.isFloorChange(),
			.full_tile = definition.hasFlag(ItemFlag::FullTile),
			.readable = definition.hasFlag(ItemFlag::CanReadText),
			.writeable = definition.hasFlag(ItemFlag::CanWriteText),
			.force_use = definition.hasFlag(ItemFlag::ForceUse) || definition.hasFlag(ItemFlag::MultiUse),
			.dist_read = definition.hasFlag(ItemFlag::AllowDistRead),
			.rotatable = definition.hasFlag(ItemFlag::Rotatable),
			.hangable = definition.hasFlag(ItemFlag::IsHangable),
			.hook_south = definition.hasFlag(ItemFlag::HookSouth),
			.hook_east = definition.hasFlag(ItemFlag::HookEast),
			.decays = definition.hasFlag(ItemFlag::Decays),
		};
	}

	// Collects the brush's items (a RAW brush has one, others report their related items) and
	// builds the tooltip text. Runs once per shown tooltip, never per frame.
	// The brush's own items, in brush order so the main one comes first. Grounds and walls report
	// their border and door items through getRelatedItems too; those would mix other items' ids
	// and flags into the tip, so only the ground tiles and wall pieces are taken for them.
	std::vector<uint32_t> TooltipItemIds(Brush& brush) {
		std::vector<uint32_t> item_ids;
		const auto add = [&item_ids](uint32_t item_id) {
			if (item_id != 0 && std::ranges::find(item_ids, item_id) == item_ids.end()) {
				item_ids.push_back(item_id);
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
		} else {
			std::vector<uint16_t> related;
			brush.getRelatedItems(related);
			for (const uint16_t item_id : related) {
				add(item_id);
			}
		}
		return item_ids;
	}

	std::string BuildBrushTooltip(Brush& brush) {
		const std::vector<uint32_t> item_ids = TooltipItemIds(brush);

		std::vector<PaletteTooltip::ItemFlagFacts> items;
		items.reserve(item_ids.size());
		for (const uint32_t item_id : item_ids) {
			if (const ItemDefinitionView definition = g_item_definitions.get(item_id)) {
				items.push_back(FlagFactsOf(definition));
			}
		}

		const std::string name = brush.getName();
		return PaletteTooltip::Build(PaletteTooltip::Facts {
			.name = name,
			.kind = BrushKindLabel(brush),
			.item_ids = item_ids,
			.items = items,
		});
	}

	static constexpr int TIMER_INTERVAL = 16;
	static constexpr float INTER_THRESHOLD = 0.01f;
	static constexpr float INTER_FACTOR = 0.2f;
}

VirtualBrushGrid::VirtualBrushGrid(wxWindow* parent, const DynamicTilesetDefinition* _tileset, int iconSizePx) :
	NanoVGCanvas(parent, wxID_ANY, wxVSCROLL | wxWANTS_CHARS),
	BrushBoxInterface(_tileset),
	icon_size_px(std::clamp(iconSizePx, 32, 128)),
	selected_index(-1),
	hover_index(-1),
	columns(1),
	item_size(0),
	observed_tileset_size(_tileset ? _tileset->size() : 0),
	m_display_brushes(),
	m_animTimer(this) {

	m_indicatorDogEar = g_settings.getBoolean(Config::PALETTE_INDICATOR_DOGEAR);
	const int loadedSpacing = g_settings.getInteger(Config::PALETTE_GRID_SPACING);
	m_gridSpacing = (loadedSpacing == 2 || loadedSpacing == 6) ? loadedSpacing : 4;

	item_size = rme::ui::grid::CellWidth(icon_size_px);

	Bind(wxEVT_LEFT_DOWN, &VirtualBrushGrid::OnMouseDown, this);
	Bind(wxEVT_MOTION, &VirtualBrushGrid::OnMotion, this);
	Bind(wxEVT_LEAVE_WINDOW, &VirtualBrushGrid::OnLeave, this);
	Bind(wxEVT_MOUSEWHEEL, &VirtualBrushGrid::OnWheel, this);
	Bind(wxEVT_SIZE, &VirtualBrushGrid::OnSize, this);
	Bind(wxEVT_SHOW, &VirtualBrushGrid::OnShow, this);
	Bind(wxEVT_TIMER, &VirtualBrushGrid::OnTimer, this);

	RefreshBrushList();
	UpdateLayout();
}

VirtualBrushGrid::~VirtualBrushGrid() {
	m_tooltipTimer.Stop();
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
	// Indices change with the list (filter, sort, tileset change): drop a pending or shown tip.
	m_tooltipDelay.Reset();
	HideTooltip();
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

	if (!m_hasOverrideBrushes && observed_tileset_size != (tileset ? tileset->size() : 0)) {
		observed_tileset_size = tileset ? tileset->size() : 0;
		RefreshBrushList();
		UpdateLayout();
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
	// A click answers the question the tooltip would; it stays hidden until the next cell.
	HideTooltip();
	m_tooltipDelay.MarkShown();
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

	// Delayed tooltip: a new cell restarts the wait and hides a shown tooltip.
	if (m_tooltipDelay.Hover(index, PaletteTooltip::HoverDelay::Clock::now())) {
		HideTooltip();
		if (index >= 0) {
			m_tooltipTimer.StartOnce(static_cast<int>(PaletteTooltip::kDelay.count()));
		}
	}

	event.Skip();
}

void VirtualBrushGrid::OnLeave(wxMouseEvent& event) {
	// Without this the hover highlight stayed on the last cell after the pointer left the grid.
	if (hover_index != -1) {
		hover_index = -1;
		if (!m_animTimer.IsRunning()) {
			m_animTimer.Start(TIMER_INTERVAL);
		}
		Refresh();
	}
	m_tooltipDelay.Reset();
	HideTooltip();
	event.Skip();
}

void VirtualBrushGrid::OnWheel(wxMouseEvent& event) {
	// Scrolling moves another cell under the pointer: hide the tip; the next motion starts the
	// wait for whatever cell is under it then.
	HideTooltip();
	m_tooltipDelay.Reset();
	event.Skip();
}

bool VirtualBrushGrid::IsPointerOverGrid(const wxPoint& pointer) const {
	// Another window over the palette (a menu, a dialog, an alt-tabbed app) or a palette page that
	// was switched away hides the grid without a leave event; the window under the pointer and
	// the active app tell.
	return IsShownOnScreen() && wxTheApp && wxTheApp->IsActive() && wxFindWindowAtPoint(pointer) == this;
}

void VirtualBrushGrid::OnTooltipTimer() {
	if (m_tooltipPopup && m_tooltipPopup->IsShown()) {
		if (!IsPointerOverGrid(wxGetMousePosition())) {
			m_tooltipDelay.Reset();
			HideTooltip();
		}
		return;
	}
	ShowDueTooltip();
}

void VirtualBrushGrid::ShowDueTooltip() {
	const auto now = PaletteTooltip::HoverDelay::Clock::now();
	const std::optional<int> due = m_tooltipDelay.Due(now);
	if (!due) {
		// The timer may fire a little early: wait for the rest instead of dropping the tip.
		if (const auto remaining = m_tooltipDelay.Remaining(now); remaining > std::chrono::milliseconds::zero()) {
			m_tooltipTimer.StartOnce(static_cast<int>(remaining.count()) + 1);
		}
		return;
	}
	const int index = *due;
	if (index < 0 || static_cast<size_t>(index) >= m_display_brushes.size() || !m_display_brushes[index] || !IsShownOnScreen()) {
		return;
	}
	const wxPoint pointer = wxGetMousePosition();
	const wxPoint client = ScreenToClient(pointer);
	if (!IsPointerOverGrid(pointer) || HitTest(client.x, client.y) != index) {
		return;
	}
	if (!m_tooltipPopup) {
		m_tooltipPopup = new HoverTipPopup(this);
	}
	m_tooltipPopup->ShowAt(BuildBrushTooltip(*m_display_brushes[index]), pointer);
	m_tooltipDelay.MarkShown();
	// While the tip is up, keep checking it still belongs on screen.
	m_tooltipTimer.Start(kTooltipWatchMs);
}

void VirtualBrushGrid::HideTooltip() {
	m_tooltipTimer.Stop();
	if (m_tooltipPopup) {
		m_tooltipPopup->HideTip();
	}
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
	if (!event.IsShown()) {
		m_tooltipDelay.Reset();
		HideTooltip();
	}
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
