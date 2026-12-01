# Brush Creator: borders, ground, wall and doodad brushes from unused items

## 1. Pattern & Key Files

File > Brush Creator... (#1150) builds a border and ground, wall and doodad brushes from items no brush
uses yet and writes them to the client's data files. Decide and Apply are split:

- `brushes/creator/brush_creator_model.{h,cpp}`: the decisions. Pools (`InPool`), `GroupConsecutive` /
  `GroupByName`, the drafts (`BorderDraft`, `GroundDraft`, `WallDraft` per `WallAlignment`, `DoodadDraft`),
  `TilesetTarget`, `Validate`, `NextBorderId`, `ExportSummary`.
- `io/brush_creator_xml.{h,cpp}`: `<border>` / `<brush type="ground|wall|doodad">` XML, new tileset
  documents, materials.xml include targets. `io/collection_tileset_xml.h`: `EnsurePaletteTilesetInclude`.
- `io/brush_creator_service.{h,cpp}`: `Export`. When a write fails it puts back the files already written;
  a file it cannot put back is listed in `not_restored` and may stay partly written.
- `io/brush_creator_files.{h,cpp}`: file work without editor state (`WriteBytes` and `SaveDocument` check
  the close too, `FindTilesetFile`), tested on temporary folders.
- `ui/dialogs/brush_creator/`: `CandidatePanel` left; a notebook with Border and ground, Wall and Doodad
  pages; shared `ChanceItemList` and `TilesetTargetChoice`. Tests: `tests/test_brush_creator.cpp`.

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
input.existing_brush_names = names; // also tilesets of the Terrain/Doodad palettes
const auto result = BrushCreatorService::Export(input); // ok, border_id, written_files, not_restored
```

## 4. Invariants & Pitfalls

- Brushes go to `brush_creator.xml` next to the client's brush files; a file-only materials.xml section
  gets an include. Include paths are read with '/' (the loader also accepts `\`). A chosen existing tileset
  gets a `<brush name>` in the file that declares it (`FindTilesetFile`, also through folder includes); a
  new one gets its own file at `GetTilesetFilePath(palette, name)` and a palettes.xml include (skipped when
  a folder include covers it).
  Brushes choosing one tileset share its document; a name already in the palette is rejected.
- Write order: creator files, tilesets, palettes.xml, materials.xml, so no file points at an unwritten one.
  A failed write restores the files already written and removes new ones (`not_restored` lists failures).
- Validation: names unique against loaded brushes and each other; the loaders reject an item that already
  has a brush, so a ground of "Grounds without a border" cannot join a new ground brush. `Export` also
  rejects items an earlier export put in `brush_creator.xml` when the data was not reloaded since
  (`ExportedBrushItems`). The chances of one pool (ground, wall alignment, doodad) must add up to at most
  `INT_MAX`, the loaders' total. `NextBorderId` is nullopt when the highest border id is `UINT32_MAX`.
- The border label comment goes through `CommentText`, so a name with "--" keeps the XML valid.
- Walls: every used alignment needs a chance above 0; "corner" is the north-west diagonal. No doors.
- Doodads: single items only (no composites or alternates); thickness a/b with 1 <= a <= b <= 100.
- Reloading frees sprites: detach the edge buttons first and bind them again, also when it fails.
- "Group as border" places pieces by their sprite (`ClassifyBorderPiece`); unreadable ones are listed to check
  until the author sets or clears their edge. Loading a draft notifies the window once.
