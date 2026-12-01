# UI Tile Animation

## 1. Pattern & Key Files

Items and creatures in UI views (palettes, item grids, lists, properties,
search results, outfit chooser) animate on their own clock, apart from the map.
Show > UI Tile Animation picks the mode: **Always**, **On Hover** (default) or
**Off** (`Config::UI_TILE_ANIMATION_MODE`).

- `source/util/ui_tile_animation.h/.cpp`: mode, texture filtering (`Config::UI_SPRITE_FILTERING`: `Nearest` vs `Smooth`), shared clock, frame cache keys, and OTClient-aligned creature animation timing (`SelectCreatureAnimationSprite`, `CreatureAnimationFrame`, `CreatureAnimationDelayMs`).
- `source/util/nanovg_canvas.h/.cpp`: `NanoVGCanvas::HoverAnimation`, the frame
  chosen in `GetOrCreateItemImage` / `GetOrCreateSpriteTexture` /
  `GetOrCreateOutfitTexture`, and the repaint timer.
- `NanoVGTooltipPopup::InnerCanvas` overrides `IsPointerOver()` so floating palette/item tooltip cards animate in `On Hover` and `Always` alongside their 800 ms `"Decays to"` chain cycle; `MapCanvas` and `TooltipDrawer` remain static/separate.
- Frames come from the shared UI sprite factory (`ui-sprite-factory.md`); `util/lru_image_cache.h` keeps their GPU textures and invalidates automatically when `UI_SPRITE_FILTERING` changes.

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

- Frame 0 keeps a texture's own cache key; other frames use bits 48 to 61 (`FrameCacheKey`). Item keys use bit 62, outfit keys bit 63.
- A paint that drew no moving frame asks for no repaint, so the timer stops by itself when the pointer leaves (On Hover) or the mode is Off.
- On Hover needs the view to repaint when the hovered cell changes; every `NanoVGCanvas` also repaints on mouse enter.
- Each paint sets the view's texture cache limit (`TextureCacheLimit`, base 1024 to 4096) to hold all animated frames without evicting per step; while another program is in front, Always checks back every 500 ms.
- Creatures fall back from 1-frame Idle to `walking_group` when present (80 ms/step for >2 phases, 205 ms for <=2); classic pre-10.50 walks skip frame 0 at 205 ms (`AnimateAlways` uses `round(1000 / frames)` ms).
- An outfit with 128 or more frames does not fit the frame bits and stays still.
