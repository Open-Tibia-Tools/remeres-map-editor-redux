# NanoVG UI Tooltips & Grid Card Patterns

## 1. Pattern & Key Files

- `source/ui/controls/hover_delay.h`: pure `HoverDelay` state machine (`kDefaultHoverDelay = 500 ms`, configurable delay, `Remaining()` for early MSW timer ticks).
- `source/ui/controls/nanovg_tooltip_popup.{h,cpp}`: `NanoVGTooltipPopup` (`wxPopupWindow` + non-scrollable `NanoVGCanvas`) and `NanoVGTooltipController` (shared `TooltipTimer`, live `g_settings` delay/enable lookup, 250 ms pointer-over-owner watch).
- `source/palette/controls/brush_tooltip_model.{h,cpp}`: pure `BuildBrushCardData`, `BuildItemCardData`, `ComputeLayout(..., LayoutOptions { tile_size })` (1-column vs 2-column auto-detection, 3×3 spatial autoborder/carpet/table grids with docked `Corners` column, wall pieces + doors, and 2D-packed multi-tile doodad `Composites`).
- `source/palette/controls/brush_tooltip_card.{h,cpp}`: fact collectors and `BrushTooltipCardRenderer` (reads `Config::PALETTE_TOOLTIP_TILE_SIZE` by default or accepts test override) using `Theme::Role::TooltipWindow*`, `TooltipSlot*`, and `BrushCategory*`.
- `source/rendering/ui/tooltip_layout.{h,cpp}`: zero-dependency `ComputeMapTooltipSlotGeometry`, `ComputeMapTooltipWidth`, and `ComputeMapTooltipCullingMargins` for `TooltipDrawer` (`Config::MAP_TOOLTIP_TILE_SIZE` cached in `DrawingOptions::map_tooltip_tile_size`).
- Consumers: `VirtualBrushGrid`, `CollectionBrushGrid`, and `VirtualItemGrid` (`BrushItemsGrid`, `CollectionItemGrid`, `ItemGridPanel`).
- Tests: `tests/test_palette_tooltip_model.cpp`, `tests/test_tooltip_layout.cpp`, `tests/test_preferences_model.cpp`, `tests/test_subtype_pattern.cpp`.

## 2. When to Use It

- Use `NanoVGTooltipController` + `NanoVGTooltipPopup` for rich, multi-column, sprite-backed hover cards on any `NanoVGCanvas` control instead of `wxWindow::SetToolTip`.
- Configure visibility, delay, and slot sizes via **Preferences → Interface** (`Config::PALETTE_TOOLTIP_ENABLED`, `Config::PALETTE_TOOLTIP_DELAY_MS` default `500 ms`, `Config::PALETTE_TOOLTIP_TILE_SIZE`, and `Config::MAP_TOOLTIP_TILE_SIZE`, both default `32 px`; presets `{24, 32, 48, 64, 96}`). Palette/grid icon size presets live in `kPaletteTileSizes` (`{32, 48, 64, 96, 128}`).
- Keep `TooltipDrawer` (`source/rendering/ui/tooltip_drawer.*`) strictly isolated to `MapCanvas` hot-path rendering; share only `Theme` color roles.

## 3. Minimal Usage

```cpp
m_tooltipController = std::make_unique<rme::ui::tooltip::NanoVGTooltipController>(
	this,
	[this](const wxPoint& pt) { return HitTest(pt.x, pt.y); },
	[this](int idx) { return PaletteTooltip::MakeBrushTooltipRenderer(*m_brushes[idx]); }
);
// Forward OnHoverIndex(idx), OnLeave(), OnClick(), OnWheel(), OnShow(shown), OnListRebuilt().
```

## 4. Invariants & Pitfalls

- **Non-scrollable `NanoVGCanvas`:** `NanoVGCanvas` only calls `SetScrollbar` / wheel scrolling when `HasFlag(wxVSCROLL)` is set; popup and button canvases must omit `wxVSCROLL`.
- **Pre-first-paint sizing:** `NanoVGCanvas::GetNVGContext()` is `nullptr` until the first `OnPaint`; `INanoVGTooltipRenderer::MeasurePrePaint` computes initial client size with `wxInfoDC`, and `InnerCanvas::OnNanoVGPaint` calls `SyncLayoutFromPaint` (`wxWeakRef`-guarded) if exact `nvgTextBounds` differ.
- **No pointer overlap:** `PlacePopupNearPointer` keeps the popup outside `screen_point` so the 250 ms `wxFindWindowAtPoint(pointer) == owner` watch never closes the popup on edge clamping.
- **Crisp 32-bit item textures & context cleanup:** `NvgUtils::CreateItemTexture` uses `NVG_IMAGE_NEAREST` and `SubtypePattern::Slot::CacheKey64(uint32_t)`; `~NanoVGCanvas`, `~MapCanvas`, and `~IngamePreviewCanvas` call `IMAGE_MANAGER.InvalidateNanoVGContext(m_nvg.get())` before destroying `NVGcontext`.
