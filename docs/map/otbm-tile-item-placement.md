# Ground-Variant Borders & OTBM Tile Item Placement

## 1. Pattern & Key Files
- `source/brushes/ground/ground_border_placement.h` — pure `constexpr` decisions `DecideBorderGroundReset` & `DecideBorderItemPlacement` (`BorderPlacementAction::{ReplaceTileGround, InsertIntoTileItems}`).
- `source/map/tile_operations.cpp` & `source/brushes/ground/ground_border_calculator.cpp` — `cleanBorders` resets border-variant `tile->ground` back to base ID; `addBorderItem` replaces `tile->ground->setID(...)` for matching `isGroundTile()` variants instead of stacking into `tile->items`.
- `source/io/otbm/otbm_tile_item_placement.h` & `otbm_tile_item_applier.{h,cpp}` — pure `DecideOtbmTileItemPlacement` (`OtbmItemSlot` -> `OtbmTileItemAction::{PlaceAsGround, InsertIntoTileItems}`) used by `tile_serialization_otbm.cpp` and `live_socket.cpp`.
- `source/brushes/ground/auto_border.{h,cpp}` & `ground_brush_loader.cpp` — `AutoBorder::bindGroundEquivalent` attaches `BorderBaseGroundId` and `editorData().brush` solely to `isGroundTile()` items.

## 2. When to Use It
Do:
- Route every deserialized OTBM or live-protocol tile item through `ApplyOtbmTileItemPlacement` with explicit `TileAttribute` / `ChildNode` slot.
- Let opaque `isGroundTile()` border variants with `BorderBaseGroundId != 0` (`356..367`, `449..456`, `778..789`, `3182..3188`, `4632..`) replace `tile->ground` directly (`1` ground item in memory and OTBM).
Don't:
- Don't stack base ground + equivalent border (`101 + 364`) on one tile, and don't add save-time ground elision or load-time expansion hacks.
- Don't mutate `tile->items` inside `GroundBorderCalculator` `<specific>` loops while iterating; defer non-ground overlay insertions (`4661`) until after the loop.

## 3. Minimal Usage
```cpp
if (tile->ground) {
	if (const auto base = rme::brushes::ground::DecideBorderGroundReset(true, tile->ground->isInvalidOTBMItem(), tile->ground->borderBaseGroundId())) {
		tile->ground->setID(*base);
	}
}
rme::io::otbm::ApplyOtbmTileItemPlacement(*tile, rme::io::otbm::OtbmItemSlot::ChildNode, std::move(item));
TileOperations::update(tile); // Or once after batched item placement.
```

## 4. Invariants & Pitfalls
- **Legacy Maps (`4.2.0` & Duplicate `101 + 364`):** `ChildNode` `364` on an empty tile or over simple matching `101` (`!isComplex && !isInvalid`) promotes directly to `tile->ground = 364`; `AID`/`UID` grounds keep children intact.
- **Standalone Void Borders (`<optional id="2"/>`, `371..382`) & `3189`:** Keep `BorderBaseGroundId == 0`, stay in `tile->items` (`tile->ground == nullptr` on void), and preserve OTB `ITEM_GROUP_GROUND` for `UnreachableCleaner`.
- **Randomize Guard:** `SelectionOperations::randomizeSelection` and `MapProcessor::randomizeMap` skip tiles where `tile->ground->borderBaseGroundId() != 0`.
