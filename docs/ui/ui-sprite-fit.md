# UI Sprite Fitting

## 1. Pattern & Key Files

Every UI slot that shows an item, brush or creature draws its sprite at one
scale for both axes, centred, so 2x1, 1x2 and oversized sprites keep their shape.

- `source/util/sprite_fit.h`: `rme::ui::FitSpriteInSlot` (the box a sprite
  takes in a slot) and `CenteredOffset` (where content starts in a square wx
  icon). Free of wxWidgets and NanoVG; tested in `tests/test_sprite_fit.cpp`.
- `source/util/grid_cell_renderer.h/.cpp`: `rme::ui::grid::DrawSpriteFitted`
  draws a NanoVG texture into a slot through `FitSpriteInSlot`;
  `DrawCellIcon` uses it for grid and card icons.
- `source/ui/icons/sprite_icon_service.cpp`: wx icons centre their frame with
  `CenteredOffset`.

## 2. When to Use It

- Do draw sprite textures with `DrawSpriteFitted` (or `DrawCellIcon` for a
  grid cell), never with a bare `nvgRect` the size of the slot.
- Do pass the whole slot; the helper finds the texture size itself.
- Don't scale by width or height alone: a 64x32 sprite in a 32x32 slot must
  become 32x16, not 32x32.

## 3. Minimal Usage

```cpp
const int texture = GetOrCreateItemImage(item_id);
rme::ui::grid::DrawSpriteFitted(vg, slot.x, slot.y, slot.width, slot.height, texture);

// Without NanoVG: the box to draw in.
const rme::ui::SpriteBox box = rme::ui::FitSpriteInSlot(64, 32, 0.0f, 0.0f, 32.0f, 32.0f);
// box == { 0, 8, 32, 16 }
```

## 4. Invariants & Pitfalls

- An empty sprite or slot gives an empty box and draws nothing.
- Small sprites are scaled up to the slot (the icon size setting is a zoom),
  large ones down; NanoVG UI sprite filtering follows `Config::UI_SPRITE_FILTERING` (`Nearest` default vs `Smooth`).
- `CenteredOffset` never returns a negative offset: content larger than the
  canvas starts at 0 and is clipped by the caller.
