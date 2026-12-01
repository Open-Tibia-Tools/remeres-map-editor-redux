# UI Tile Animation

## 1. Pattern & Key Files

Items and creatures in UI views (palettes, item grids, lists, properties,
search results, outfit chooser) animate on their own clock, apart from the map.
Show > UI Tile Animation picks the mode: **Always**, **On Hover** (default) or
**Off** (`Config::UI_TILE_ANIMATION_MODE`).

- `source/util/ui_tile_animation.h/.cpp`: mode, shared clock, frame cache keys.
- `source/util/nanovg_canvas.h/.cpp`: `NanoVGCanvas::HoverAnimation`, the frame
  chosen in `GetOrCreateItemImage` / `GetOrCreateSpriteTexture` /
  `GetOrCreateOutfitTexture`, and the repaint timer.
- Frames come from the shared UI sprite factory (`ui-sprite-factory.md`); `util/lru_image_cache.h` keeps their textures.

## 2. When to Use It

- Do wrap the texture fetch of each cell in a `HoverAnimation` scope with that
  cell's hover state, so On Hover animates only the cell under the pointer.
- Do fetch item and creature textures through the `NanoVGCanvas` methods above;
  they pick the frame and ask for the next repaint.
- Don't start your own timer for sprite animation.
- Content moving under a still pointer (scroll, new height in `UpdateScrollbar`)
  sends a motion event at the pointer, so hover follows (`canvas_scroll.h`).
- A card with several sprites gives each slot its own scope (`container_card_slots.h`).

## 3. Minimal Usage

```cpp
for (int i = first; i < last; ++i) {
	const HoverAnimation hover_animation(*this, i == m_hoverIndex);
	const int texture = GetOrCreateItemImage(ItemAt(i));
	rme::ui::grid::DrawCellIcon(vg, IconRect(i), texture, badge);
}
```

## 4. Invariants & Pitfalls

- Frame 0 keeps a texture's own cache key; other frames use bits 48 to 61
  (`FrameCacheKey`). Item keys are tagged with bit 62, outfit keys with bit 63.
- A paint that drew no moving frame asks for no repaint, so the timer stops by
  itself when the pointer leaves (On Hover) or the mode is Off.
- On Hover needs the view to repaint when the hovered cell changes; every
  `NanoVGCanvas` also repaints on mouse enter.
- Each paint sets the view's texture cache limit to the base (1024) plus one
  entry per frame of every animated sprite it drew, up to 4096
  (`TextureCacheLimit`), so Always does not rebuild a full palette's frames at
  every step. While another program is in front, Always checks back every 500 ms.
- An outfit with 128 or more frames does not fit the frame bits and stays still.
