# UI Sprite Factory

## 1. Pattern & Key Files

One place composes the UI frames of items, sprites and creature outfits, and
one program-wide cache keeps them for every view. The map keeps its own
renderer.

- `source/ui/icons/ui_sprite_factory.h/.cpp`: `rme::ui::UiSpriteFactory`
  (`Item`, `GameSpriteFrame`, `OutfitFrame` and their cache keys).
- `source/ui/icons/sprite_frame_cache.h/.cpp`: `SpriteFrameCache`, RGBA frames
  by key, least recently used first past 64 MiB of pixels.
- `source/ui/icons/outfit_composite.h/.cpp` and `source/util/nvg_utils.h`
  (`CreateCompositeRGBA`): the compositions the factory runs. The outfit rules
  (addons, colour masks, frames, bounds) are in `ui/icons/outfit_layers.h`.
- `source/util/rgba_blend.h`: straight-alpha "source over" for every composition.
- `source/ui/controls/outfit_view.h/.cpp`: one outfit in a NanoVG view.

## 2. When to Use It

- Do draw items and creatures through `NanoVGCanvas::GetOrCreateItemImage`,
  `GetOrCreateSpriteTexture` or `GetOrCreateOutfitTexture`; they ask the factory
  and keep one GPU texture per frame in the view.
- Do use `SpriteIconService::Generate` when a wx bitmap is needed; it lays the
  same frame on the icon background.
- Don't compose sprite pixels by hand in a widget.

## 3. Minimal Usage

```cpp
const rme::ui::SpriteFrame& frame = rme::ui::UiSpriteFactory::Item(id, std::nullopt, 0);
if (frame && frame.visible) {
	UseRgba(frame.rgba.get(), frame.width, frame.height); // before the next factory call
}
```

## 4. Invariants & Pitfalls

- A returned frame is valid only until the next call into the factory.
- The cache empties itself when `GraphicManager::getGeneration()` changes
  (client graphics cleared), since sprite pointers and item looks change.
- Keys: sprite pointers below bit 48, frames in bits 48 to 61, 32-bit item IDs via `CacheKey64` (bits 0..41) tagged with bit 62, outfits with bit 63 (`ui_tile_animation.h`; `OutfitKey` hashes `body_walking`/`mount_walking` so Idle and `walking_group` never collide).
- Multi-tile animated items union cell occupancy across all frames in `CreateCompositeRGBA`, keeping sparse cells aligned. Crop dimensions still follow each frame's cell sizes and match across frames when those per-cell sizes are equal; `VisualSimilarityService` passes `crop_empty_cells = false`.
- A frame that failed to compose is cached empty, so it is not retried.
