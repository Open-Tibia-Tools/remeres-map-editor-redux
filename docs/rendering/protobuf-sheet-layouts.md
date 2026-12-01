# Protobuf Sprite Sheet Layouts & Large-Sprite Culling

## 1. Pattern & Key Files
- `rendering/core/protobuf_sheet_layout.h`: header-only, pure functions.
  - `protobuf_sheet::SpriteSizeForType` maps a catalog `spritetype` (0-38) to a sprite size, or `nullopt`.
  - `SpritesPerSheet` and `CellForOffset` cover the 384x384 sheet geometry.
  - `SpriteCullingMarginPixels` gives the off-screen culling margin.
- `rendering/core/sprite_archive.{h,cpp}`: `loadProtobuf` stores each sheet's sprite size, skips unknown types with a warning, and exposes `maxSpriteDimension()`. `readProtobufRgba` cuts sprites with `CellForOffset`.
- `rendering/core/texture_atlas.h`: `MAX_SPRITE_SIZE = 384`, so a whole-sheet sprite fits the atlas.
- `rendering/core/render_view.{h,cpp}`: `sprite_margin_pixels`, set from `GraphicManager::getSpriteCullingMarginPixels()`, is used by `IsTileVisible`, the margin-less `IsPixelVisible`/`IsRectVisible`, `MapLayerDrawer` and the in-game preview.

## 2. When to Use It
Do:
- Read sprite sizes from `SpriteSizeForType`.
  - Types 0-3 are the CipSoft layouts.
  - Types 4-38 are the extended layouts used by OTClient and Assets Editor (sizes 32-384 px, including 256, 160 and 320).
- Cull tiles with `view.sprite_margin_pixels` (or the margin-less overloads). A sprite is anchored at the bottom-right of its tile and reaches `dimension - 32` px up and left.

Don't:
- Don't cast `spritetype` to an enum or fall back to 32x32. An unknown type must be reported, not drawn as a wrong 32x32 cut.
- Don't hardcode `PAINTERS_ALGORITHM_SAFETY_MARGIN_PIXELS` in a new draw path. With 384 px sprites it would pop tiles at the screen edge.

## 3. Minimal Usage
```cpp
const auto size = protobuf_sheet::SpriteSizeForType(entry.value("spritetype", int64_t { 0 }));
if (!size) { ++unknown_layout_sheets[type]; continue; }
const auto cell = protobuf_sheet::CellForOffset(*size, sprite_id - sheet.first_id);
// cell->column * size->width, cell->row * size->height = top-left pixel in the sheet

vp.sprite_margin_pixels = g_gui.gfx.getSpriteCullingMarginPixels();
if (!view.IsPixelVisible(draw_x, draw_y)) { return; }
```

## 4. Invariants & Pitfalls
- Sheets are filled row by row from the top-left. Sizes that do not divide 384 (160, 256, 320) hold only whole sprites, so the rest of the sheet is unused.
- Every size is a multiple of the 32 px atlas cell. All large sprites share the atlas's one `large_search_hint_`, so mixed sizes fragment layers.
- A sprite from a skipped sheet has no sheet, so `readRGBA` fails and it is not drawn (like a missing sprite). `loadProtobuf` adds one warning per unknown `spritetype`.
- The margin is `max(192, max sprite dimension)`. It is 192 for `.spr` and CipSoft clients, so their culling cost is unchanged.
