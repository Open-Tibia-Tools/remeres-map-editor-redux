# OTClient-Style Creature Labels, Health Bars & Timers

## 1. Pattern & Key Files
- `source/rendering/drawers/entities/creature_label_layout.h`: pure layout/palette Decide logic (`ComputeCreatureNameBarLayout`, `ComputeCreatureTimerLayout`, `ShouldDisplayCreatureTimer`, `FormatSpawnTimerInto`, `CreatureLabelPalette::kGreen` `#00BC00`, `31x4`/`29x2` bar metrics, 8-way `1px` outline offsets).
- `source/rendering/drawers/entities/creature_drawer.h/.cpp`: `CreatureDrawer::ResolveSpriteDisplacement(const Outfit&, GraphicManager&)` resolves raw sprite `drawoffset_x`/`y` (lookItem=0, lookMount priority, unknown-outfit fallback) without the `64x64` atlas shift from `getDrawOffset()`.
- `source/rendering/drawers/entities/creature_name_drawer.h/.cpp`: zero-alloc frame buffers (`VisibleName`/`VisibleTimer` with `std::array<char, 16>`) and a fixed open-addressed `std::array` text-height cache rendered in 4 NanoVG batches, controlled independently via `Config::SHOW_CREATURE_NAMES` and `Config::SHOW_CREATURE_TIMERS` (`DrawingOptions::show_creature_names`, `show_creature_timers`).
- `source/ui/theme.h/.cpp`, `source/ui/theme_font.h`, `source/app/application.cpp`, & `source/rendering/core/text_renderer.cpp`: system `"Verdana"` face applied globally (`Theme::StandardFontFace()`, `Theme::ApplyStandardFont*`, `Theme::ApplyAuiArtFonts`, `Application::FilterEvent` on `wxEVT_CREATE`/`wxEVT_SHOW`, plus NanoVG `"sans"`/`"creature"`/`"sans-bold"`).

## 2. When to Use It
Do:
- Route every creature name, health bar, and timer layout or color computation through `creature_label_layout.h` and `CreatureNameDrawer::DrawTibiaNameAndBar`.
- Toggle name+bar and timer visibility independently through `DrawingOptions` (`SHOW_CREATURE_NAMES`, `SHOW_CREATURE_TIMERS`) while gating both under `isShowingCreatures()`.
Don't:
- Do not pass `GameSprite::getDrawOffset()` as OTClient displacement — 64x64 sprites add an extra `+32` atlas margin; always call `CreatureDrawer::ResolveSpriteDisplacement`.
- Do not allocate `std::string` per label or frame in `CreatureNameDrawer::draw`; format timers into fixed stack/reusable buffers (`FormatSpawnTimerInto`).

## 3. Minimal Usage
```cpp
const auto [dx, dy] = CreatureDrawer::ResolveSpriteDisplacement(creature->getLookType(), gfx);
creature_name_drawer.addLabel(pos, creature->getName(), creature, dx, dy);
creature_name_drawer.draw(vg, view, { options.show_creature_names, options.show_creature_timers });
```

## 4. Invariants & Pitfalls
- Names and `31x4` green `#00BC00` health bars apply to both monsters and NPCs; respawn timers (`"{}s"`) display only for monsters (`!is_npc && spawntime > 0`) and ignore `show_names` when off.
- `minNameBarSpacing` (`2 px`) pushes `bar_background.y` downward when measured ascender+descender height grows, preventing text/bar overlap.
- `CreatureLabelPalette::kGreen` and `kBlack` remain map-overlay constants in `creature_label_layout.h` rather than `Theme` roles because they match OTClient in-game colors regardless of UI Dark/Light theme.
