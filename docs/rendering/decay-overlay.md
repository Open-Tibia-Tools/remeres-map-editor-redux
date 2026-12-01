# Cached NanoVG Tile Badges (Show Decay Overlay)

## 1. Pattern & Key Files
- `rendering/drawers/overlays/decay_overlay_rules.h` — pure `ShouldCollect` (toggle, in-game, zoom LOD), `BadgeInBottomRightCorner` (pill rectangle) and `HasSpawnTimeBadge` (stack above a creature spawn-time pill).
- `rendering/drawers/overlays/decay_indicator_drawer.{h,cpp}` — keeps one `Position` per badge and draws the "decay" pill (two passes: backgrounds, then text).
- `rendering/drawers/overlays/map_overlay_collector.cpp` — `TileHasDecayingItem` checks ground + items with `rme::ui::palette::ItemHasDecay`, one badge per tile.
- `rendering/map_drawer.{h,cpp}` — `OverlayCacheState::show_decay` keys the shared overlay cache; `DrawDecayIndicators` / `hasOverlays`.
- `Config::SHOW_DECAY_OVERLAY`, `DrawingOptions::show_decay_overlay`, `MenuBar::SHOW_DECAY_OVERLAY` (Show menu).

## 2. When to Use It
Do:
- Add per-tile NanoVG badges as a field of the overlay cache plus a collector branch, so tiles are scanned only on a cache miss.
- Gate collection with a pure rule (toggle, `ingame`, zoom <= 10) that both `MapDrawer::CollectOverlays` and the collector call.
Don't:
- Don't scan tiles in the draw pass, and don't allocate per frame or per tile (reuse the drawer's reserved vector).
- Don't add a new key to `OverlayCacheState` without also comparing it in `isValid`.

## 3. Minimal Usage
```cpp
const bool opt_decay = decay_overlay::ShouldCollect(options.show_decay_overlay, options.ingame, view.zoom);
// cache miss:
MapOverlayCollector::Collect(map, view, bounds, options, &editor, tooltips, doors, hooks,
	opt_decay ? &decay_indicator_drawer : nullptr);
overlay_cache.show_decay = opt_decay;
```

## 4. Invariants & Pitfalls
- The cache is invalidated by map generation, floor, zoom, bounds and every overlay toggle; a decay toggle without its cache key would leave stale badges.
- Badges have a fixed screen size; at high zoom-out they overlap neighbouring tiles, which is why the LOD cutoff applies.
- A tile whose monster has a spawn-time pill gets the decay pill stacked right above it while Show creatures is on. Collection records only whether the creature has that pill (spawn time edits change the map generation, so the cache follows); `draw` applies the lift with the current `show_creatures`, so that toggle needs no cache key.
- `ItemHasDecay` covers both decay states and the `Decays` flag; reuse it instead of re-deriving decay from attributes.
