# Palette & Item Grid Decay Markers

## 1. Pattern & Key Files

- `source/item_definitions/core/item_decay.{h,cpp}`: pure `ApplyItemDecayAttribute` (`decayto`, `decaytime`, `decay`, `duration`) and linear `ResolveItemDecayStates` yielding `ItemDecayState::{Permanent, Transforms, Vanishes, Loop, Invalid}` + `ItemDecayInfo`.
- `source/item_definitions/core/item_definitions_loader.cpp` & `item_definition_store.{h,cpp}`: resolves all XML decay chains once after `ItemDefinitionResolver::resolve(...)` and exposes `ItemDefinitionView::decayInfo()` / `decayState()`.
- `source/palette/controls/brush_decay_check.{h,cpp}`: shared `ItemHasDecay`, zero-allocation `BrushHasDecay(const Brush&, std::vector<uint16_t>& scratch)`, and live target registry (`RegisterDecayIndicatorTarget` / `UnregisterDecayIndicatorTarget` / `RefreshDecayIndicatorTargets`).
- `source/util/grid_cell_renderer.{h,cpp}`: `DrawDecayBadge(vg, iconRect)` renders one consistent amber hourglass badge (`Theme::Role::Warning`) in the top-left corner of `iconRect`.
- `source/palette/controls/tileset_grid_toolbar.{h,cpp}`: `Part_DecayMarkers` / `TOOL_DECAY_MARKERS` (`ICON_HOURGLASS_HALF`, persisted via `Config::PALETTE_INDICATOR_DECAY`, synced via `wxEVT_UPDATE_UI`).
- `tests/test_item_decay.cpp`: standalone Catch2 suite.

## 2. When to Use It

- Call `ItemHasDecay` / `BrushHasDecay` during NanoVG grid paint in `VirtualBrushGrid`, `CollectionBrushGrid`, `VirtualItemGrid`, and `AdvancedFinderResultsView` with a member scratch buffer so paint loops allocate zero heap memory.
- Keep grid cells uncluttered with a single hourglass indicator; surface detailed `Transforms`/`Vanishes`/`Loop`/`Invalid`, total duration, and the `"Decays to"` item progression + `"empty"` tail inside `PaletteTooltip`.

## 3. Minimal Usage

```cpp
const bool show_decay = g_settings.getBoolean(Config::PALETTE_INDICATOR_DECAY);
if (show_decay && rme::ui::palette::BrushHasDecay(*brush, m_decayScratch)) {
	rme::ui::grid::DrawDecayBadge(vg, iconRect);
}
```

## 4. Invariants & Pitfalls

- **Keep paint loops allocation-free:** Reuse a member `std::vector<uint16_t>` scratch buffer and generation-invalidated contiguous pointer tables (`BrushDecayCache`, rebuilt in one pass on `Brushes`/`ItemDefinitionStore` generation changes) so grid paint performs zero per-frame or per-brush heap allocations and never reads stale definitions after client/XML reloads.
- **Keep badge corners disjoint:** Bottom-left is reserved for `DrawDogEarBadge`, top-right for `DrawRemoveBadge`, and top-left for `DrawDecayBadge` (wrapped in `nvgSave`/`nvgRestore`).
