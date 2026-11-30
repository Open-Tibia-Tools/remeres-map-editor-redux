# Palette Icon Size & Pane Layout Persistence

## 1. Pattern & Key Files
- `palette/palette_icon_settings.{h,cpp}` — pure `PaletteIconSettings` decisions: `ResolvePaletteIconSettings` (saved size + style), `WithPaletteTileSize`, `WithPaletteListMode`, `PaletteStyleForIconSettings`, `ResolveSupportedTileSize`.
- `palette/palette_common.{h,cpp}` — `LoadPaletteIconSettings` / `StorePaletteIconSettings`, the only reads and writes of `Config::PALETTE_TILE_SIZE` and `Config::PALETTE_DYNAMIC_STYLE`.
- `ui/managers/palette_layout_plan.{h,cpp}` — pure `SplitPaletteLayout`, `PlanPaletteRestore`, `ResolveRestoredPaneName`, `PlanPaletteLayoutSave`.
- `ui/managers/layout_manager.cpp` (`LoadPerspective`, `SavePerspective`, `ApplySavedPaneInfo`) and `PaletteManager::CreatePalette` apply them to wxAUI.
- Tests: `tests/test_palette_persistence.cpp`.

## 2. When to Use It
Do:
- Change the shared icon size / list mode through `ChangeIconSettings(With...(...))` on a page; the settings are the only copy.
- Compare against `LoadPaletteIconSettings()` in `OnSwitchIn` so a change on another page (All Items, Terrain, ...) shows up.
- Match saved palette panes by pane name (`PlanPaletteRestore`); apply saved pane info with `LayoutManager::ApplySavedPaneInfo`.
Don't:
- Don't cache the icon size in statics or write a page's own `tile_size` back to the settings: another page may have changed it.
- Don't pick a palette by its index in `g_palettes.palettes`: `CreatePalette` pushes to the front and `ActivatePalette` reorders it.
- Don't call `LoadPaneInfo` on a live pane without resolving the name: wxAUI asserts on duplicate pane names.

## 3. Minimal Usage
```cpp
void MyPalettePage::OnSwitchIn() {
	if (const PaletteIconSettings saved = LoadPaletteIconSettings(); saved != icon_settings) {
		ShowIconSettings(saved); // views and toolbar only, no write
	}
}
actions.list_mode = [this](bool list) {
	ChangeIconSettings(WithPaletteListMode(LoadPaletteIconSettings(), list));
};
```

## 4. Invariants & Pitfalls
- Every list spelling (`listbox`, `textlistbox`, `List style`) is list mode; an unsupported saved size takes the size of a `64x64 px` / `128x128 px` style, then 32.
- `SavePerspective` writes the shown palettes; when every palette is hidden it writes the most recently active one shown, at the size it had while last shown (`PaletteWindow` records it from its size events in `LastShownPaneSize`; `HiddenPaneSaveSize` applies it to docked panes), never read from the hidden window; without palettes it keeps the stored layout.
- `CreatePalette(saved_info)` applies the saved size before the first layout: wxAUI sizes a new dock from its panes' best sizes once.
- The Brush Items window keeps its own size (`Config::BRUSH_ITEMS_ICON_SIZE`, read through `ResolveSupportedTileSize`).
