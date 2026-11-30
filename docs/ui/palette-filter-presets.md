# Palette filter presets: category filters that compose with the search box

## 1. Pattern & Key Files

- `source/palette/filters/item_category_rules.{h,cpp}`: pure. `PaletteFilters::Category` (All, Grounds, Borders, Walls, Doodads, Tables/Carpets, Doors, Containers, Unassigned, Missing Border), `ItemFacts`, `Matches`, labels and stable keys.
- `source/palette/filters/brush_category_facts.{h,cpp}`: reads `ItemFacts` from item definitions (`FactsOfItem`) and from palette brushes (`FactsOfBrush`); `BrushMatches` is what the grid calls.
- `source/palette/controls/tileset_grid_toolbar.{h,cpp}`: `Part_Presets`, a check tool (shapes icon) that opens the preset menu; pressed while a preset other than All is active. `Actions::preset` reports the pick, `SetPreset` reflects it.
- `source/palette/controls/virtual_brush_grid.{h,cpp}`: `SetCategory` narrows the tileset (or the search override list) before the text search.
- Palettes: `AllItemsPalette` (saved as `ALL_ITEMS_PALETTE_CATEGORY`) and `BrushPalettePanel` (terrain, doodad, item, RAW...; saved per palette as `palette_filters.<name>.category`).
- Tests: `tests/test_palette_filter_presets.cpp`.

## 2. When to Use It

- Pick a preset, then type in the search box to search inside it. "Unassigned (no brush)" lists items no brush places (only reachable through RAW). "Missing Border" lists walkable floors, or ground brushes, whose ground brush has no `<border>` and no optional border; water and mountains (unpassable) are left out.
- Walls exclude wall door pieces; those are under Doors. Creature, spawn, house and other non-item brushes show only under All.
- New presets: add a `Category` and its rule with a test; the menu is built from `AllCategories()`.

## 3. Minimal Usage

```cpp
actions.preset = [this](PaletteFilters::Category picked) { SetCategory(picked); };
toolbar = new TilesetGridToolbar(this, std::move(actions), TilesetGridToolbar::Part_Standard | TilesetGridToolbar::Part_Presets);
// SetCategory: remember and save the pick, toolbar->SetPreset(picked), grid->SetCategory(picked).
```

## 4. Invariants & Pitfalls

- Filter in the grid, not by passing a filtered list as `SetFilterQuery`'s override source: override lists are search results, and a click on one jumps to the brush's own palette page.
- Facts are read only when the list is rebuilt (preset, search, sort, or the first paint after the tileset grew), not on every frame.
- `JumpToTilesetAndBrush` falls back to All when the preset hides the target brush. In All Items, an item outside the preset (e.g. picked from the map) is not shown until the preset is set back to All.
