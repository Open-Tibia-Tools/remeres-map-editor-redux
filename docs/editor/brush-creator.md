# Brush Creator: borders, ground, wall and doodad brushes from unused items

## 1. Pattern & Key Files

File > Brush Creator... (#1150) builds a border and ground, wall and doodad brushes from unused items and
writes them to the client's data files. Decide and Apply are split:

- `brushes/creator/brush_creator_model.{h,cpp}`: decisions. Pools (`InPool`), grouping, the drafts,
  `TilesetTarget`, `Validate`, `NextBorderId`, `ExportSummary`.
- `io/brush_creator_xml.{h,cpp}`: the XML (`<border>`, `<brush type="ground|wall|doodad">`, tilesets,
  include targets). `io/brush_creator_files.{h,cpp}`: close-checked writes, `FindTilesetFile`.
- `io/brush_creator_service.{h,cpp}`: `Export`. `ui/dialogs/brush_creator/`: the window and its panels.
- Tests: `tests/test_brush_creator.cpp` (files on temporary folders).

## 2. When to Use It

Do: add a brush kind as a draft with `Validate` rules and an `Append...` XML function with a test. Take
item facts from the loaded data (ground-border flag, `ItemFlag::IsBorder`, `Unpassable`, editor data).

Don't: detect brushes by name, put file writes or wx calls in the model, or call
`CollectionXmlService::EnsurePaletteInclude` from `Export` (it writes palettes.xml at once).

## 3. Minimal Usage

```cpp
BrushCreator::ExportInput input;
input.wall = draft; // WallDraft with items per alignment
input.export_wall = true;
input.wall_tileset = { BrushCreator::TilesetTarget::Mode::New, "Marsh" };
input.existing_brush_names = names;
const auto result = BrushCreatorService::Export(input); // ok, border_id, written_files, not_restored
```

## 4. Invariants & Pitfalls

- Brushes go to `brush_creator.xml` next to the client's brush files (include paths read with '/'). An
  existing tileset is extended in the file that declares it, also through folder includes; a new one gets
  its own file and a palettes.xml include unless a folder include covers it.
- Write order: creator files, tilesets, palettes.xml, materials.xml. A failed write puts back the files
  already written; one that cannot be put back is in `not_restored` and may stay partly written.
- Validation: unique names; no item that has a brush, also from an earlier export not reloaded yet
  (`ExportedBrushItems`); a pool's chances add up to at most `INT_MAX`; `NextBorderId` nullopt at `UINT32_MAX`.
- The border label comment goes through `CommentText`, so "--" in a name keeps the XML valid.
- Walls: every used alignment needs a chance above 0; "corner" is the north-west diagonal; no doors.
- Doodads: single items only; thickness a/b with 1 <= a <= b <= 100.
- Reloading frees sprites: detach the edge buttons first and bind them again, also when it fails.
- "Group as border" places pieces by their sprite shape; guessed ones are listed until their edge is set.
