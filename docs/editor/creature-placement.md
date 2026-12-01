# Creature Placement Rules

## 1. Pattern & Key Files
- `source/brushes/creature/creature_placement.h` — dependency-free `constexpr` decision layer: `CreaturePlacement::Input` (plain flags), `Check(Input) -> Result` and `Describe(Result)` (status bar text).
- `source/brushes/creature/creature_brush.{h,cpp}` — `checkPlacement(map, position)` reads the tile and `AUTO_CREATE_SPAWN` into an `Input`; `canDraw` is its `Allowed` case; `placesNpc()` is overridden by `MonsterBrush` / `NpcBrush`.
- `source/rendering/ui/drawing_controller.cpp` — shows `Describe(result)` in the status bar when a click is rejected and clears it on the next allowed placement.
- `source/editor/operations/draw_operations.cpp` — a creature brush drag (smear) only touches tiles where `SmearTouchesTile` says so: no empty tiles on void and no empty undo entries (#1172).
- `source/map/tile_operations.{h,cpp}` — `TileOperations::placeArrivingCreature`: a creature brought by a paste (`CopyOperations::paste`) or a move (`SelectionOperations::moveSelection`) follows the same rules through `ForArrival` (#1173); `CreatureArrival` holds the operation's settings and the spawns it brings or replaces; `mergeIncoming` keeps the destination's creature until the arrival is accepted.
- `source/brushes/creature/creature_left_out.h` — `LeftOut` counts rejected arrivals per reason; `DescribeLeftOut` is the status text.
- `tests/test_creature_placement.cpp` — the rules as Catch2 cases, no map or wx needed; `tests/test_creature_arrival_map.cpp` runs real pastes and moves.

## 2. When to Use It
Do:
- Ask `CreatureBrush::checkPlacement` whenever you need the reason a placement fails (status text, tooltips, overlays); use `canDraw` only for a yes/no answer.
- Add a new rule as an `Input` field plus a `Result` value with a `Describe` text, and a test case for it.
Don't:
- Don't re-check tile, spawn or protection-zone conditions in `MonsterBrush` / `NpcBrush` or UI code; the brushes only override `placesNpc()`.
- Don't move or paste a creature onto a tile without `placeArrivingCreature`; otherwise it can end up outside every spawn, on a blocking tile or (a monster) in a protection zone.
- Don't read `g_settings` or the map inside `creature_placement.h`; gather the facts in `checkPlacement` and keep `Check` pure.

## 3. Minimal Usage
```cpp
Brush* current = g_gui.GetCurrentBrush();
if (const CreatureBrush* brush = current ? current->as<CreatureBrush>() : nullptr) {
    const auto result = brush->checkPlacement(&editor.map, position);
    if (result != CreaturePlacement::Result::Allowed) {
        g_status.SetStatusText(CreaturePlacement::Describe(result));
        return;
    }
}
```

## 4. Invariants & Pitfalls
- Rules are checked in a fixed order (no creature type, no tile, blocking tile, no spawn, monster in PZ) and the first failure wins, so `Describe` always names one concrete reason.
- `Describe(Result::Allowed)` is empty and every other result has a non-empty text; the test enforces this.
- A tile outside every spawn is allowed only while "Place spawn with creature" (`AUTO_CREATE_SPAWN`, default on) is enabled; then drawing creates the spawn.
- NPCs may stand in protection zones; monsters may not.
- Arrivals are checked against the map as the operation leaves it: arriving spawns reach creatures by the spawn's radius (as the map's spawn count and the brush do, also for NPCs), spawns off the map or replaced by the operation do not, and a replacing tile brings its own protection-zone flag.
- A rejected arrival restores the creature a merge displaced and leaves no empty tile on void; a rejected moved creature does not move (`StaysOnSource`): it stays on its source tile like an unselected creature while that tile keeps ground or items and no moved tile lands there (its flags and spawn were never checked against the creature); otherwise it is left out (undo restores it). A spawn made for one arrival also covers the later ones of the same operation.
- On maps with spawn kinds (OTBM 5) an arrival adds its kind only to the spawn on its own tile (kept or new); spawns centred on other tiles are not part of the tile change, so they keep their kinds.
