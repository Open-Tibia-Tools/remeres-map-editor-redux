# Selection narrowing: "Keep only ▸" one entity group in one select action

## 1. Pattern & Key Files

- `source/editor/operations/selection_narrow_plan.h`: pure, header-only decision layer. `EntityGroup` (12 groups), `kEntityGroups`, `EntityGroupLabel`, the plain `ItemTraits` struct, `ClassifyItem` (one group per item, fixed priority) and `KeepsItem` (applies `BORDER_IS_GROUND`).
- `source/editor/operations/selection_narrow.{h,cpp}`: the adapter and apply half. `CollectItemTraits` reads an `Item`, `InspectTile` / `NarrowTile` deselect what is outside the group, `Apply` commits one `ACTION_SELECT` through `Selection::commitPreparedAction`.
- `source/editor/operations/search_progress.{h,cpp}`: the cancellable progress bar shared with the magic wand. `TileOperations::sameSelection` decides whether a tile copy changed.
- `source/ui/tile_context_menu_model.h` (`Command::KeepOnly`), `ui/map_popup_menu.cpp` (`AppendKeepOnlySubmenu`), `ui/gui_ids.h` (`MAP_POPUP_MENU_KEEP_ONLY_FIRST..LAST`), `ui/tile_context_actions.cpp`, `rendering/ui/map_menu_handler.cpp`.
- Tests: `tests/test_selection_narrow_plan.cpp` (priority table, labels), `tests/test_selection_narrow.cpp` (full editor: narrowing, never selecting, creatures, ground-slot doodads, `BORDER_IS_GROUND`, apply + undo), `tests/test_tile_context_menu.cpp`.

## 2. When to Use It

- Right-click inside a selection of one or more tiles, then *Keep only ▸* Ground, Borders, Walls, Wall decorations, Doors, Carpets, Tables, Doodads, Containers, Other items, Creatures or Spawns.
- Narrowing only ever **deselects**: the result is the part of the current selection that belongs to the chosen group. It never selects anything that was not selected.
- One group per click. The submenu always lists every group, so opening the menu never scans the selection.
- Tiles left with nothing selected drop out of the selection. If nothing in the selection belongs to the group, no action is created and the selection stays as it was; the status bar says so.
- Zones and houses are tile attributes, not selectable entities, so they have no group.

## 3. Minimal Usage

```cpp
// Map popup id -> group, then one undoable select action.
const auto group = SelectionNarrow::kEntityGroups[id - MAP_POPUP_MENU_KEEP_ONLY_FIRST];
SelectionNarrow::Apply(editor, group); // status bar reports the result; Ctrl+Z restores the selection
```

## 4. Invariants & Pitfalls

- Priority, one group per item: door > wall decoration (or hangable) > wall > table > carpet > border > ground slot > doodad > container > other. Tables and carpets beat the border layer because client data marks many of them as clip items (AlwaysOnBottom, top order 1), which `Item::isBorderLayer()` also reports. A door is `isDoor() || isBrushDoor()`, because brush doors carry only `IsWall` + `IsBrushDoor`. A wall decoration is a wall whose brush `is<WallDecorationBrush>()`.
- An item in the ground slot is Ground, except a doodad-brush item without a ground brush (`Tile::addItem` moves ground-typed doodads there), which is a Doodad.
- `BORDER_IS_GROUND`: selecting a border-layer piece also selects the ground and the whole border run directly above it (`Selection::add`), so with the setting on, *Keep only Ground* keeps the border pieces of that run too (carpets and tables in it stay out). *Keep only Borders* keeps only the borders either way. The setting is read in the adapter, never in the pure header.
- Apply snapshots selected **positions**, not `Tile*`: the progress bar pumps events and a live edit can swap the tile. Only changed tiles are deep-copied, and a `Change` is added only when `TileOperations::sameSelection` says the copy differs.
- One `ACTION_SELECT`, like the rectangle, lasso and magic wand. With `GROUP_ACTIONS` on, a select action committed within the stacking delay of the previous one merges into it, so Ctrl+Z then undoes both; this is how every selection behaves. The map is not marked as changed. A live client only gets a status message.
- `MapPopupMenu::Update` clears its items with `Destroy()`, not `Delete()`: `Delete()` detaches the "Keep only" submenu without freeing it.
