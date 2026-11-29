# Palette filter presets: category filters that compose with the search box

## 1. Pattern & Key Files

- `source/palette/filters/item_category_rules.{h,cpp}`: pure. `PaletteFilters::Category` (All, Grounds, Borders, Walls, Doodads, Tables/Carpets, Doors, Containers, Unassigned), `ItemFacts`, `Matches`, labels and stable keys.
- `source/palette/controls/tileset_grid_toolbar.{h,cpp}`: `Part_Presets`, a check tool (shapes icon) that opens the preset menu; pressed while a preset other than All is active. `Actions::preset` reports the pick, `SetPreset` reflects it.
- `source/palette/all_items/all_items_palette.{h,cpp}`: keeps `all_brushes` and puts only the category's items into `tileset_def.brushes`; `ApplyFilter` then runs the text search on them. Saved as `ALL_ITEMS_PALETTE_CATEGORY` ("all", "grounds", ...).
- Tests: `tests/test_palette_filter_presets.cpp`.

## 2. When to Use It

- All Items palette: pick a preset, then type in the search box to search inside it. "Unassigned (no brush)" lists items no brush places (no ground/wall/table/carpet/door brush, no doodad brush, not a border piece): the ones only reachable through RAW.
- Walls exclude wall door pieces; those are under Doors.
- New presets: add a `Category` and its rule with a test; the menu is built from `AllCategories()`.

## 3. Minimal Usage

```cpp
actions.preset = [this](PaletteFilters::Category picked) { SetCategory(picked); };
toolbar = new TilesetGridToolbar(this, std::move(actions), TilesetGridToolbar::Part_Standard | TilesetGridToolbar::Part_Presets);
// SetCategory: keep the matching brushes in tileset_def.brushes, then grid->SetFilterQuery(text).
if (PaletteFilters::Matches(category, FactsOf(raw->getItemID()))) { tileset_def.brushes.push_back(brush); }
```

## 4. Invariants & Pitfalls

- Do not pass the category list as `VirtualBrushGrid::SetFilterQuery`'s override source: override lists are search results, and a click on one jumps to the brush's own palette page.
- Facts come from item definitions and editor data (`brush`, `doodad_brush`), which the brush loaders fill; they are read when the preset or the loaded items change, never while painting.
- With a preset active, selecting an item outside it (e.g. from the map) does not show it in All Items until the preset is set back to All.
- Not done yet (#1150): presets in the brush palettes, a data-file preset definition, the "Missing Border" audit and the creator tools.
