# NanoVG UI Tooltips & Grid Card Patterns

## 1. Pattern & Key Files

- `source/ui/controls/hover_delay.h`: pure `HoverDelay` state machine (`kDefaultHoverDelay = 500 ms`, configurable delay, `Remaining()` for early MSW timer ticks).
- `source/ui/controls/nanovg_tooltip_popup.{h,cpp}`: `NanoVGTooltipPopup` (`wxPopupWindow` + non-scrollable `NanoVGCanvas`, discrete `AnimTimer` driven via `INanoVGTooltipRenderer::AnimationIntervalMs()` / `SetAnimationStep(uint32_t)` so MSW early timer ticks never skip frames) and `NanoVGTooltipController` (shared `TooltipTimer`, live `g_settings` delay/enable lookup, 250 ms pointer-over-owner watch).
- `source/palette/controls/brush_tooltip_model.{h,cpp}`: pure `BuildBrushCardData`, `BuildItemCardData`, `FormatTypeSubtitle`, `FormatCompactDuration`, `DescribeFlags`, `ToneForAttribute`, `SelectAnimatedFrameIndex`, and `ComputeLayout(..., LayoutOptions { tile_size })` (compact left `Properties` table with swatch-only `Light`/`Minimap` RGB squares + concise `Decays` status/duration, sunken divider, and single-column `AttributeGroup`s splitting multi-item differences/conflicts into `Main brush` + `Others` or a single `Attributes` list; 2-column left width decoupled from header width with balanced `10*k` divider gaps and synchronized Band 1 / Band 2 header baselines even when the right column has no second band; `"Ground Variants"` for `Ground` vs `"Variants"` for other brush types; auto-detected right column with ~2 px spaced 3×3 `Default Autoborder`/`Carpet Layout`, docked vertical `SE, SW, NE, NW` corners, 3×2/2×3 strip carpets, hollow 3×3 flush composite `"Wall Layout"` via `full_border_table`→`half_border_table` fallback with occupied `(span_x, span_y)` scaling + `"Wall Pieces"` linear fallback for `{H, V}`/untouchable walls + `Doors`, `W/H/E` + docked `N/V/S` tables, 2D-packed `Composites` scaling up to 8 cols for dense sets, `"Rotate to"` strip, and single-slot animated `"Decays to"` cycling `source → targets... → empty` in `animated_frames` at 800 ms with bottom-right `"1/N"` step indicator while keeping static `header_slot`).
- `source/util/composite_bounds.h`: pure `SpriteComposite::ComputeOccupiedGridBounds` helper trimming empty sub-tile quadrants (e.g., Tibia 7.40 `#919` `[0,0,0,4214]`) in `NvgUtils::CreateCompositeRGBA` (`CompositeOptions::crop_empty_cells = true`) while keeping exact `1×1` border edge alignment.
- `source/palette/controls/brush_tooltip_card.{h,cpp}`: fact collectors (`GameSprite` light/minimap color + `rme::lighting::s_palette_table` / `::minimap_color`, directional floor-change & `ItemDefinitionView` roles, cycle-safe `RotateTo` chain, and `ItemDecayInfo` / `ItemDecayState` `Decays to` chain via `CollectDecayChain`) and `BrushTooltipCardRenderer` using `Theme::Role::Tooltip*`, `Success`/`Warning`/`TooltipTeleport`, and `BrushCategory*`.
- `source/rendering/ui/tooltip_layout.{h,cpp}`: zero-dependency `ComputeMapTooltipSlotGeometry`, `ComputeMapTooltipWidth`, and `ComputeMapTooltipCullingMargins` for `TooltipDrawer` (`Config::MAP_TOOLTIP_TILE_SIZE` cached in `DrawingOptions::map_tooltip_tile_size`).
- Consumers: `VirtualBrushGrid`, `CollectionBrushGrid`, and `VirtualItemGrid` (`BrushItemsGrid`, `CollectionItemGrid`, `ItemGridPanel`). See also `docs/ui/palette-decay-markers.md`.
- Tests: `tests/test_palette_tooltip_model.cpp`, `tests/test_item_decay.cpp`, `tests/test_composite_bounds.cpp`, `tests/test_tooltip_layout.cpp`, `tests/test_preferences_model.cpp`, `tests/test_subtype_pattern.cpp`.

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
- **Crisp/Smooth 32-bit item textures, unified animation & context cleanup:** `NvgUtils::CreateItemTexture` and `NanoVGCanvas` share `Config::UI_SPRITE_FILTERING` (`Nearest` default vs `Smooth`), `SubtypePattern::Slot::CacheKey64(uint32_t)`, and `rme::ui::grid::DrawSpriteFitted`; `InnerCanvas` overrides `IsPointerOver()` and `BrushTooltipCardRenderer::Paint` enters `HoverAnimation` so animated items/creatures animate inside tooltips alongside `"Decays to"` (while `MapCanvas` `TooltipDrawer` stays static); `~NanoVGCanvas`, `~MapCanvas`, and `~IngamePreviewCanvas` call `IMAGE_MANAGER.InvalidateNanoVGContext(m_nvg.get())` before destroying `NVGcontext`.
