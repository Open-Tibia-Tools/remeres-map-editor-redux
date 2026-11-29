# Ground border variants: alternate border sets for one ground brush

## 1. Pattern & Key Files

- `data/<version>/brushes/*.xml` (grounds): `<alternate_border name="...">` inside a ground `<brush>` holds `<border>` blocks, same format as BME. Older editors ignore the element. `data/1310`: grass and cave offer "thick border" (borders 120/121, the same sets as the "(alternate border)" brushes).
- `source/brushes/ground/border_variant_choice.{h,cpp}`: pure. `BorderVariantIdSets`, `ChooseBorderVariant` (which variant the 3x3 around a tile shows), `GroundBorderVariantSelection` (the variant picked for one brush).
- `source/brushes/ground/ground_brush.{h,cpp}`: `BorderVariant`, `getBorderSet`, `findBorderVariant`, `rebuildBorderVariantIds`; variant pieces count in `getRelatedItems` and `ownsBorderItem`. `ground_brush_loader.cpp` parses the element.
- `source/brushes/ground/ground_border_calculator.cpp`: `calculate(map, tile, variant)` resolves the border set per brush. `TileOperations::borderize` and `GroundBrush::doBorders` pass the selection; `DrawOperations` and the autoborder preview pass `g_brush_manager.GetGroundBorderVariant()`.
- UI: in the palette a ground brush with variants has an accent badge in the bottom right corner (`rme::ui::grid::DrawVariantBadge`; not in search grids that jump to another palette); the badge or a right click opens `ShowGroundBorderVariantPopup` (`source/ui/ground_border_variant_picker.{h,cpp}`) with a 3x3 preview per set (keys 1-9, arrows, Enter, Esc), as in BME. The preview (`GroundBorderVariantPreview::Build`) puts the lowest borderless lower ground around the centre so outer borders show, and draws only the centre ground and the border items. Also the "Border variant" choice in Tool Options and Edit > Border Options > Next Ground Border Variant (Ctrl+Alt+A).
- Tests: `tests/test_border_variant_choice.cpp` (pure), `tests/test_ground_border_variants.cpp` (real map and the picker preview, in `test_magic_wand_plan`).

## 2. When to Use It

- Pick a set, then paint: the painted brush's borders use it. Default is a pick too: it keeps the default set even where the tiles around show a variant. Selecting another brush clears the pick (session only); without one, painting keeps the variant the tiles around show. The autoborder preview at the cursor follows a change at once.
- Every other recalculation (painting another brush next to it, the tiles around an erased area, Borderize Selection/Map, paste, undo) keeps the variant a tile already shows: border pieces around the tile that belong to exactly one variant (and not to the default set) vote; a tie or no vote gives the default set.
- Names must be unique and not "default"; only `<border>` children are read. `<clear_borders/>` clears the variants too.

## 3. Minimal Usage

```xml
<brush name="grass" type="ground" server_lookid="4526" z-order="3500">
	<item id="4526" chance="2500"/>
	<border align="outer" id="1"/>
	<alternate_border name="rocky">
		<border align="outer" id="7"/>
	</alternate_border>
</brush>
```

## 4. Invariants & Pitfalls

- No global state: the selection is passed explicitly, and only `calculate` calls whose selection names the same brush use it.
- Evidence: autoborder pieces and `with` items count for every set; items a specific case replaces count only for variants, so a variant piece the default set merely replaces still marks the variant.
- Loading: `GroundBrushLoader::loadBorderBlock` parses one `<border>` for the default set and for `loadBorderVariant`; the id sets are rebuilt on every exit, also when a load fails.
- The picker popup scrolls when its cards are taller than 3/4 of the display; arrow keys keep the selected card in view.
- Evidence is collected once per `calculate`, before the tile's old borders are removed, and only when a brush involved has variants; brushes without variants pay nothing.
- A variant's borders also set the brush's has-outer/inner flags (as in BME), so a ground whose only inner border is in a variant still borders.
- OTBM is unchanged: borders are ordinary items, the variant is recovered from them on the next recalculation.
