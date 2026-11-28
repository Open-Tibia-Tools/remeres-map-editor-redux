# Palette hover tooltip: a delayed, themed popup with the brush's item facts

## 1. Pattern & Key Files

- `source/palette/controls/palette_tooltip_model.{h,cpp}`: pure. `ItemFlagFacts` (the flags a mapper asks about), `DescribeFlags`, `Build` (name, type, item ids, union of flags, decay) and `HoverDelay` (when the tip of the hovered cell is due). `kDelay` is 1000 ms.
- `source/ui/controls/hover_tip_popup.{h,cpp}`: `HoverTipPopup`, a `wxPopupWindow` with Theme colors (`TooltipBg`, `TooltipBodyText`) placed below-right of the pointer and kept on its display.
- `source/palette/controls/virtual_brush_grid.{h,cpp}`: the adapter. `TooltipItemIds` takes the brush's own items in brush order (RAW: its item; ground: its tiles; wall: its pieces without doors; others: `getRelatedItems`) and `BuildBrushTooltip` reads their definitions. `TooltipTimer` (`Notify` calls the grid) is one-shot while waiting and a 250 ms check while the tip is up; motion, leave, click, wheel, hide and list rebuilds drive `HoverDelay`.
- Tests: `tests/test_palette_tooltip_model.cpp`.

## 2. When to Use It

- Rest the pointer on a brush cell for 1 s: a popup shows its name, type, item ids and the union of the items' flags (always Walkable/Unpassable and Moveable/Unmovable, then Pickupable, Stackable, Blocks missiles/pathfinder, Has elevation, Floor change, Full tile, Readable/Writeable, Force use, Distance read, Rotatable, Hangable, Hook south/east) and whether any of them decays.
- Moving to another cell restarts the wait; leaving the grid, clicking, scrolling, filtering or sorting hides the popup, and so does anything that covers or hides the palette (checked every 250 ms). A cell shows its tip once per hover.
- Long lists end with "+N more" (8 ids, 14 flags).

## 3. Minimal Usage

```cpp
if (m_tooltipDelay.Hover(index, Clock::now())) {   // another cell: hide and wait again
	HideTooltip();
	if (index >= 0) m_tooltipTimer.StartOnce(PaletteTooltip::kDelay.count());
}
// TooltipTimer::Notify -> ShowDueTooltip -> popup->ShowAt(BuildBrushTooltip(brush), wxGetMousePosition());
```

## 4. Invariants & Pitfalls

- Never `wxToolTip::SetDelay`: it is app-wide on MSW/GTK and would change every tooltip in the editor. The grid owns its own timer and popup.
- The tooltip timer is a `wxTimer` subclass calling back directly: the grid's animation handler is bound to every `wxEVT_TIMER` of the grid and would otherwise eat its ticks.
- The text is built when the tip shows, never in the paint path, so painting allocates nothing for it.
- The popup opens below-right of the pointer, so the grid keeps the mouse; moving onto the popup leaves the grid and hides it. It is a child of the grid and is destroyed with it.
- The tip shows only when the window under the pointer is the grid, the app is active and the pointer is still on the same cell. A switched palette page or a window on top sends no leave event, so the 250 ms check hides a shown tip instead.
- Grounds and walls list only their own items: `getRelatedItems` also returns their border and door items, whose ids and flags (Unpassable on a walkable ground) would be misleading.
- `wxTimer` on Windows can fire a few milliseconds early. `ShowDueTooltip` then restarts the timer for `HoverDelay::Remaining` instead of dropping the tip.
