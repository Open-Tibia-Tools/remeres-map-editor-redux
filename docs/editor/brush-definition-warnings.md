# Brush definition warnings: checks that need every brush file loaded

## 1. Pattern & Key Files

- `source/brushes/brush_definition_check.{h,cpp}`: pure. `BrushFacts` (name, type, item count) and `EmptyBrushWarning`.
- `source/game/materials.cpp`: `CheckBrushDefinitions` collects the facts of every XML brush (ground, wall, wall decoration, doodad, table, carpet) after `unserializeMaterials` and appends the warnings to the load warnings.
- Tests: `tests/test_brush_definition_check.cpp`.

## 2. When to Use It

- A brush that places no item is reported as `brush_definitions: brush="..." type=... places no items (declared but never defined?)` in the load-warnings dialog/log.
- Typical causes: a forward declaration (`<brush name="icy mountain" type="ground"/>`) that no file completes, or content in another type's syntax (a `type="wall"` brush with doodad `<alternate>` blocks, which the wall loader does not read).
- Per-item problems (unknown ids, wrong item group) stay with the loaders that read the items.

## 3. Minimal Usage

```cpp
brush->getRelatedItems(items);
if (auto warning = BrushDefinitionCheck::EmptyBrushWarning({ name, "wall", items.size() })) {
	warnings.push_back(std::move(*warning));
}
```

## 4. Invariants & Pitfalls

- Runs once per data load, after every brush file, so a declaration completed by a later file is not reported.
- A ground brush with only an optional border (mountain-style) counts its optional border as an item.
- RAW, creature, house, waypoint and the other tool brushes are built in and skipped.
