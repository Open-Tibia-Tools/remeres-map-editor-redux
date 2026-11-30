# Tile Properties inspector: three sections, a searchable stack and checked id fields

## 1. Pattern & Key Files

- `source/ui/tile_properties/tile_inspector_model.{h,cpp}`: pure. `KindLabel` (container, podium, depot, door, teleport, fluid, text, stack, ground, border, item), `RowSubtitle` ("id 2160 · stack"), `CountLabel` ("×25"), `MatchesFilter` (search), `RowActionAt`/`RowActionSlot` (inline row actions), `ActionIdError`/`UniqueIdError`/`TierError` and `MaxCount`.
- `source/ui/tile_properties/tile_properties_panel.{h,cpp}`: one scrolling column with three `wxCollapsibleHeaderCtrl` sections: Tile (position, map flags, spawn and creature), Contents, Properties.
- `source/ui/tile_properties/browse_field_list.{h,cpp}`: Contents. A search box and `TilePropertiesListBox` (NanoVG): icon, name, "id · kind", count, then delete / up / down glyphs at the row's right end.
- `source/ui/tile_properties/item_property_panel.{h,cpp}`: Action ID and Unique ID as `NumberTextCtrl`, committed together on Enter or focus loss. The per-type panels (door, depot, teleport, container) still extend it.
- `source/ui/properties/property_validator.cpp`: the dialogs use the same id rules.
- `source/editor/operations/inspector_targets.{h,cpp}`: several tiles. `InspectorItemTarget` (position, stack row, id) and `Apply`/`Delete`/`Select`, each one action (or one internal selection) over all targets.
- `source/ui/tile_properties/count_field_edit.h`: pure. `CountFieldEdit` decides what the Count spin control writes.
- Tests: `tests/test_tile_inspector_model.cpp` (pure) and `tests/test_inspector_targets.cpp` (real map, linked into `test_magic_wand_plan`), `tests/test_count_field_edit.cpp`.

## 2. When to Use It

- Search hides rows whose name does not contain the text (any case) and whose id does not start with it, as in BME.
- Row glyphs: × deletes the item, ˄/˅ move it in the stack. Disabled moves (ground, ends of the stack) are faint and swallow the click. From the keyboard: Delete, Alt+Up, Alt+Down on the selected row. After a delete or move exactly one item of the tile is selected.
- Action ID must be 0 or 100–65535, Unique ID 0 or 1000–65535. An invalid value shows an error line and is not written; nothing pops up.
- Several tiles selected (as in BME): Contents lists the selected items grouped by id, most frequent first, with "×N" places; Tile shows each map flag as "n/total" (mixed box when only some tiles have it) and a toggle sets or clears it on all tiles. Picking a kind shows its form for all places: a value they do not share is an empty "mixed" field, and only typed fields are written. "Select on map" selects those items as a click would (with Border is Ground on, their ground too), "Delete from N places" (or ×) removes them. Unique ID is locked for several places (it would duplicate), the count is written on Enter or focus loss, and a click on a mixed flag box sets the flag on all tiles. Fluids, texts, doors, teleports, depots and containers stay single-item edits.
- Add a new caption kind or value rule to the model first, with a test, then use it from the panel.

## 3. Minimal Usage

```cpp
if (!TileInspector::MatchesFilter(filter, item->getID(), item->getName())) {
	return; // row hidden
}
const auto action = TileInspector::RowActionAt(rect.GetRight() - x, FromDIP(22));
if (auto error = TileInspector::ActionIdError(value)) {
	id_error_label->SetLabelText(wxstr(*error)); // and do not commit
}
```

## 4. Invariants & Pitfalls

- With a search active, list indices are not stack rows. Every action, the context menu and `ItemContextActions::Execute` take the stack row (`StackRowAt`/`IndexOfStackRow`), never the list index.
- Row captions are built when the stack or filter changes, never while painting.
- The action click handler is bound after `NanoVGListBox`'s and runs first; it does not `Skip`, so an action never also selects the row. The action can rebuild the rows: nothing after it may touch them.
- Id fields commit only while the item is still on the live tile at its position on the current editor's map (`IsCurrentItemLive`); a focus loss can arrive after the tile was replaced.
- The id fields accept a wider range than the ids (±999999): `NumberTextCtrl::CheckRange` clamps silently, so with a 0–65535 field 100000 would be stored as 65535. Only a changed id is checked, and after an error the edit stays pending for the next Enter. A list click calls `SetOnBeforeInputCallback` first so typed ids are committed before the form reloads.
- Several tiles: the panel drops every pointer into the old selection as soon as it changes. A selection change collects the kinds 150 ms later (`aggregate_timer`), so dragging does not rebuild per mouse move; an edit made from the panel (`RefreshAfterPanelEdit`) and "Select on map" (an internal session, which does not notify) rebuild at once, so the next click lands; other map edits keep the pause. Above `kMaxAggregateTiles` (50000) it only shows the count. Targets are resolved again on every edit; a row holding another id is skipped. The picked kind is kept across rebuilds by id.
- Count: on focus loss MSW fills a cleared spin control with its minimum and reports it as a spin change, after the commit handler ran. `CountFieldEdit` ignores that report (and the control echoing a value just committed), writes nothing for a cleared field and shows the kept count again (`Settle`, via `CallAfter`).
- The id error line always keeps its height, so an error never resizes the scrolling column. After showing or hiding a form, call `RelayoutColumn` so the scroll range follows.
