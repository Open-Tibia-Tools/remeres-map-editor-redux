# Shared Creature Animation (Map, In-Game Preview, UI)

## 1. Pattern & Key Files
- `rendering/core/creature_animation.h` — pure rules (Decide): `CreatureAnimationSpec`, `CreatureAnimationFrame` / `StepMs` / `DelayMs` (OTClient Idle, `walking_group`, AnimateAlways, pre-10.50 walk cycle skipping frame 0, 80 / 205 / `round(1000 / frames)` ms), `DrawCreatureDynamically`, `ShortestStepMs`, `CreatureAnimationSettingOnLoad`.
- `rendering/core/creature_animation_sprite.{h,cpp}` — applies the rules to a `GameSprite`: `SelectCreatureAnimationSprite` (one-frame Idle → walking group), `BuildCreatureSpec`, `CreatureFrame`, `OutfitAnimationStepMs`, and `ElapsedMs`, the one creature clock.
- Users: `CreatureDrawer::BlitCreature` (map, In-Game Preview, brush/paste previews), `ChunkCacheManager::bakeChunk` + `renderDynamicOverlays`, `util/ui_tile_animation.h` (re-exports the rules for palettes and lists).
- Toggles: Show > Show Tile Animation (`Config::SHOW_PREVIEW`, `DrawingOptions::show_tile_animation`), Show > Show Creature Animation (`Config::SHOW_CREATURE_ANIMATION`, `DrawingOptions::show_creature_animation`), and Show > UI Tile Animation for UI views.

## 2. When to Use It
Do:
- Resolve any creature frame through `SelectCreatureAnimationSprite` + `CreatureFrame` with `RenderFrameContext::creature_elapsed_ms`, so the map, the preview and the UI agree.
- Leave animated creatures out of chunk VBOs: mark `CachedChunk::animated_creature_mask` and let the dynamic pass blit them, so creature frames never re-bake terrain.
Don't:
- Don't use `GameSprite::getAnimationFrame(ctx.elapsed_time)` for outfits: that is the tile clock, paused by Show Tile Animation.
- Don't add per-frame allocations in the dynamic creature pass; it walks the chunk masks only.

## 3. Minimal Usage
```cpp
const auto target = animation::SelectCreatureAnimationSprite(*idle);
GameSprite* spr = target.using_walking_group ? idle->getWalkingGroup() : idle;
const int frame = ctx.options.show_creature_animation
	? animation::CreatureFrame(*spr, target.using_walking_group, ctx.creature_elapsed_ms)
	: 0;
```

## 4. Invariants & Pitfalls
- A chunk re-bakes only when it holds an animated creature and the "drawn per frame" decision flips (toggle, or crossing zoom 10); `creatures_drawn_dynamic` records the last decision.
- Beyond zoom 10 the dynamic pass is skipped, so animated creatures are baked (still) there instead of vanishing.
- `creature_animation_step_ms` only counts creatures drawn per frame; tile steps pace the repaint loop only while Show Tile Animation is on.
- Settings files written before the split have no `show_creature_animation` key; it inherits `show_preview` on load.
