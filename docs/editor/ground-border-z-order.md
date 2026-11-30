# Ground Border Z-order Modes

## 1. Pattern & Key Files
- `source/brushes/ground/ground_border_z_order.h` — pure: `GroundBorderZOrder` (Off, Higher, BorderOnly, Lower), `GroundBorderZOrderContext` (mode + the painted brush), `DecideGroundBorderZOrder` (which border a tile gets from one neighbour), `EffectiveGroundZOrder` (the `GroundZOrderKey` a ground counts with) and the `Config::GROUND_BORDER_Z_ORDER` encoding.
- `source/brushes/ground/ground_brush.cpp` — `GroundBrush::getBrushTo(first, second, z_order)` applies the rule; `effectiveZOrder` also orders the border clusters in `GroundBorderCalculator::calculate`.
- `source/brushes/managers/brush_manager.cpp` — `GetGroundBorderZOrder() const`: the setting for the current ground brush by value, or `std::nullopt`.
- `source/editor/operations/draw_operations.cpp`, `source/brushes/managers/autoborder_preview_manager.cpp` — painting and its preview pass the context to `TileOperations::borderize`.
- UI: Tool Options > Other > "Z-order" (ground brushes). Tests: `tests/test_ground_border_z_order.cpp`.

## 2. When to Use It
Do:
- Pick Higher to make the painted ground lay its outer border over every neighbour, whatever the z-orders in the data; Lower to make every neighbour border onto it; Border only to give just the painted tiles the neighbour's border and leave the neighbours untouched.
- Pass the context only where the user paints (strokes, their border ring and the preview).
Don't:
- Don't pass it to paste, undo, Borderize Selection/Map or Lua: those recalculate with the brush data's z-order.
- Don't read `g_settings` inside `ground_border_z_order.h`; keep it pure.

## 3. Minimal Usage
```cpp
// Painting: the mode applies to the current ground brush only.
TileOperations::borderize(new_tile.get(), &editor.map, g_brush_manager.GetGroundBorderZOrder());

// Elsewhere: the brush data decides.
TileOperations::borderize(tile, &map);
```

## 4. Invariants & Pitfalls
- The mode only changes pairs where exactly one of the two grounds is the painted brush; empty neighbours keep the usual zilch borders, and friends still never border each other.
- Cluster order uses `GroundZOrderKey` (int64): Higher ranks the painted ground above every int32 z-order and below the optional (mountain) border (`kOptionalBorderZOrderKey`), Lower below every int32 z-order, so no brush at the limits ties with it.
- Higher, Border only and Lower decide by rule, not by comparing z-orders: on the winning side the tile takes the other ground's outer border, never its own inner one.
- Like BME, the result is ordinary border items: a later recalculation without the mode (Borderize, paste) goes back to the data's z-order.
- The setting (`ground_border_z_order`, 0 off / 1 higher / 2 border only / 3 lower) is kept between sessions; unknown values mean Off.
