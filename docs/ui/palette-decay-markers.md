# Palette decay markers: what happens to a brush's items over time

## 1. Pattern & Key Files

- `source/item_definitions/core/item_decay.{h,cpp}`: pure. `ResolveItemDecayStates` follows every item's `decayTo` chain and returns `Permanent`, `Transforms`, `Vanishes`, `Loop` or `Invalid`; `WorstItemDecayState` and `ItemDecayStatePriority` pick the state to show for a brush with several items.
- `source/item_definitions/core/item_definition_types.h`: `ItemDecayInfo` (decay configured, `decayTo` target, `duration`) and `ItemDecayState`.
- `ApplyItemDecayAttribute` (same file, pure) turns one items.xml `decayTo`, `decaytime`/`decay` or `duration` attribute into `ItemDecayInfo`; `source/item_definitions/formats/xml/xml_item_parser.cpp` calls it for `XmlItemFragment::decay`. The resolver copies it into the row and `item_definitions_loader.cpp` resolves the chains once all rows are known. `ItemDefinitionView::decayInfo()` and `decayState()` expose the result.
- `source/palette/controls/virtual_brush_grid.cpp`: `BrushDecayState` takes the worst state over the brush's own items (RAW: its item; ground: its tiles; wall: its pieces; others: `getRelatedItems`). `source/util/grid_cell_renderer.cpp`: `DrawDecayBadge`.
- `source/palette/controls/tileset_grid_toolbar.{h,cpp}`: `Parts::DecayMarkers` (an `enum class` with `|`, `&`, `~` and `Has`), the hourglass toggle, backed by `Config::PALETTE_INDICATOR_DECAY` (on by default).
- Tests: `tests/test_item_decay.cpp`, `tests/test_tileset_size_watch.cpp`.

## 2. When to Use It

- A brush cell whose items decay shows a round marker in the icon's top-left corner:
  - arrow (warning colour): the chain ends on an item that stays, e.g. a torch that burns down to a lasting stub;
  - cross (error colour): the chain reaches `decayTo="0"`, the item disappears on the server;
  - circular arrow (warning colour): the chain comes back to an item it already passed;
  - `?` (error colour): broken data, a decaying item without a usable `decayTo` or with a `decayTo` id that does not exist.
- Items that do not decay show nothing. A brush with several items shows the state most worth flagging: invalid, then loop, then vanishes, then transforms.
- The hourglass button in the brush palettes' toolbar (`BrushPalettePanel`) and the All Items palette turns the markers on and off for every palette at once; the choice is saved.

## 3. Minimal Usage

```cpp
// Loader: decay chains span items, so they are resolved after every row is known.
const std::vector<ItemDecayState> states = ResolveItemDecayStates(decay_nodes);

// Paint path, VirtualBrushGrid::DrawBrushItem (BrushDecayState is file-local there). The grid
// keeps one buffer member, `std::vector<uint16_t> m_decayRelatedItems;`, reused across cells and
// frames. RefreshBrushList (every list rebuild, also after a brush reload) reserves it for the
// largest listed brush, so painting does not allocate. A tileset that changed size is rebuilt after
// the paint (TilesetSizeWatch + CallAfter), never inside it.
const ItemDecayState decay = BrushDecayState(*brush, m_decayRelatedItems);
if (decay != ItemDecayState::Permanent) {
	rme::ui::grid::DrawDecayBadge(vg, iconRect, decay);
}
```

## 4. Invariants & Pitfalls

- Only `decayTo`, `decaytime` and `decay` make an item decay. A `duration` alone does not: without a target the server has nothing to decay into.
- A `decayTo` value that is not a whole unsigned number counts as no target (`Invalid`), it is never read as 0 (`Vanishes`). An empty value is ignored like a missing attribute, so `decayTo=""` alone leaves the item `Permanent`.
- Every item on a chain shares the chain's outcome, so each item is resolved once (a walk stops at the first resolved item); loops of any length end, and an item that leads into a loop is a loop too.
- Grounds and walls use only their own items: `getRelatedItems` also returns their border and door items, which belong to other brushes and would flag a ground for its border's decay.
- The setting is shared: toolbars follow it through `wxEVT_UPDATE_UI`, and `VirtualBrushGrid::RefreshAllGrids` repaints every live grid after a toggle. Grids read the setting once per paint.
- The state is looked up while painting, never cached per brush, so reloaded item definitions or brushes can never show a stale marker.
