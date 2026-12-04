# Brush Creator: borders and ground brushes from unused items

## 1. Pattern & Key Files

File > Brush Creator... (#1150) builds a border and a ground brush from items no brush uses yet and
writes them to the client's data files. Decide and Apply are split:

- `brushes/creator/brush_creator_model.{h,cpp}`: the decisions. Candidate pools (`InPool`),
  consecutive-id groups, `BorderDraft` (12 optional edges), `GroundDraft`, `ChanceForNewItem`,
  `ParseChance`, `Validate`, `NextBorderId`.
- `io/brush_creator_xml.{h,cpp}`: `<border>` / `<brush type="ground">` XML and materials.xml include targets.
- `io/brush_creator_service.{h,cpp}`: `Export`, which writes all files or none.
- `ui/dialogs/brush_creator/`: `CandidatePanel`, `BorderEditorPanel`, `GroundEditorPanel` and
  `BrushCreatorWindow`, which composes them, shows what blocks the export and runs it. Tests:
  `tests/test_brush_creator.cpp`.

## 2. When to Use It

Do: add a brush kind (wall, doodad) as a `Pool`, a draft with `Validate` rules and an `Append...` XML
function with a test. Take item facts from the loaded data (ground-border flag, `ItemFlag::IsBorder`,
editor data).

Don't: detect brushes by name, or put file writes or wx calls in the model.

## 3. Minimal Usage

```cpp
BrushCreatorService::ExportRequest request;
request.input.border = BrushCreator::SuggestBorder(group);
request.input.export_border = true;
request.input.existing_border_ids = border_ids; // from g_brushes.getBorders()
const auto result = BrushCreatorService::Export(request);
// result.ok, result.border_id, result.written_files, result.not_restored
```

## 4. Invariants & Pitfalls

- Files written:
  - New entries go to `brush_creator.xml` next to the client's border and brush files.
  - With a file-only materials.xml section, materials.xml also gets an include for it.
  - The Terrain tileset the author picked gets a `<brush name>` line. All of these are rewritten.
- Validation rejects an export before anything is written.
- A failed write puts back the files already written, and a new file is removed, so a retry starts clean.
  - Files that could not be put back are in `not_restored`; the author restores them from a backup.
- Border ids continue above the loaded borders and above borders exported but not reloaded yet.
- Reloading the data frees sprites: detach the edge buttons first and bind them again afterwards,
  also when the reload fails.
- "Group as border" reads each piece's edge from its sprite (`ClassifyBorderPiece`); pieces it cannot
  read fill the free edges and are listed for the author to check. The panel names cells as BME does.
