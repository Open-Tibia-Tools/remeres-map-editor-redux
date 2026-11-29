# Brush Creator: borders and ground brushes from unused items

## 1. Pattern & Key Files

File > Brush Creator... (issue #1150, part 2) finds items that no border or brush uses yet. The author
assembles a border and a ground brush from them, and the window writes both to the client's data
files. Pure decisions are kept apart from wx and from file writing:

- `brushes/creator/brush_creator_model.{h,cpp}`
  - `ItemFacts` and `Pool` / `InPool`: the candidate pools ("Unregistered borders", "Unassigned grounds").
  - `GroupConsecutive`: runs of consecutive ids.
  - `BorderDraft` / `Edge`: the 12 autoborder edges.
  - `GroundDraft`: items and chances, z-order, whether the border is used.
  - `Validate`: problems that block an export.
  - `NextBorderId`.
- `io/brush_creator_xml.{h,cpp}`
  - `AppendBorder`, `AppendGroundBrush`: the editor's own `<border>` and `<brush type="ground">` XML.
  - `ResolveSectionTarget` / `EnsureCreatorInclude`: where a materials.xml section loads files from.
- `io/brush_creator_service.{h,cpp}`
  - `Export`: builds every document first, then writes `brush_creator.xml` files.
  - Adds the brush to an existing Terrain tileset.
  - Adds a materials.xml include when a section has no folder include.
- `ui/dialogs/brush_creator_window.{h,cpp}`: the modal window, with candidates, 12 edge slots, a ground
  item list with editable chances, a tileset choice and the validation text.
- `tests/test_brush_creator.cpp`: pools, grouping, suggestions, validation, XML and include targets.

## 2. When to Use It

Do:
- Read item facts from the loaded data:
  - `border_like`: always on bottom with top order 1, the client's ground-border flag.
  - `registered_border`: `ItemFlag::IsBorder`, set while borders load.
  - `in_brush` / `in_doodad_brush`: the item's editor data.
- Add a new kind of brush (wall, doodad, mountain) as:
  - a new `Pool`;
  - a draft type with its own `Validate` rules;
  - an `Append...` XML function with a test.
- Keep the shipped data files untouched: new entries go to `brush_creator.xml` next to them.

Don't:
- Don't detect brushes by name (e.g. "mountain"). Broken definitions are reported by the load warnings
  and the brush definition check.
- Don't write a file before every document of the export is built. A rejected export must not change
  anything.

## 3. Minimal Usage

```cpp
BrushCreatorService::ExportRequest request;
request.input.border = BrushCreator::SuggestBorder(group);
request.input.export_border = true;
request.input.ground = { .name = "new grass", .variants = BrushCreator::SuggestVariants(ground_ids), .z_order = 3000, .use_border = true };
request.input.export_ground = true;
request.input.existing_brush_names = names; // from g_brushes.getMap()
request.input.existing_border_ids = border_ids; // from g_brushes.getBorders()
request.terrain_tileset = "Nature"; // optional
const auto result = BrushCreatorService::Export(request); // result.ok, result.border_id, result.written_files
```

## 4. Invariants & Pitfalls

- **Border ids:** a new border gets the id above every loaded border (`NextBorderId`). The ground brush
  refers to it with `<border align="outer" id>`.
- **Validation:** the brush name must be unique (case-insensitive). The ground needs at least one item
  with a chance above 0, no duplicate items, and a z-order of 0 or more. "Use the border" needs the
  border in the same export.
- **Where files go:**
  - A folder include (`<include folder="borders/">`, used by all bundled clients) loads the new file
    by itself.
  - A section with only file includes gets `<include file=".../brush_creator.xml">`. materials.xml is
    written last, so it never points at a missing file.
  - The tileset entry is appended to the existing Terrain tileset file. That file is not re-sorted.
- **Reload:** the new border and brush are loaded by File > Reload Data Files. The window offers it after
  an export, then rebuilds the candidates and edge sprites.
- **Edge suggestion:** "Group as border" assigns ids in the order n, e, s, w, cnw, cne, csw, cse, dnw,
  dne, dsw, dse (the bundled grass border). Clients order border sprites differently, so the author
  checks each edge.
