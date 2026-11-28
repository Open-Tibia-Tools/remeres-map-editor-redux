# Ruler: a toggled canvas tool that measures tiles with a NanoVG overlay

## 1. Pattern & Key Files

- `source/map/tile_distance.h`: pure measurement. `MeasureTiles(a, b)` gives dx/dy/dz, the inclusive bounding box (`width` x `height` tiles), Chebyshev and Manhattan steps and the straight-line distance. `FormatRulerLabel` writes the label into a caller buffer with `std::format_to_n`, so a frame allocates nothing.
- `source/rendering/ui/ruler_gesture.h`: pure state machine `RulerGesture` (off, armed, measuring, shown). One per `MapCanvas`, so each map view keeps its own ruler.
- `source/rendering/drawers/overlays/ruler_overlay_drawer.{h,cpp}`: NanoVG drawer. Both end tiles outlined, a line between their centres, a label box next to the end tile kept inside the view. Theme colors (`Accent`, `TooltipBg`, `TooltipBodyText`) over a dark halo.
- `source/rendering/ui/map_display.cpp`: `ToggleRuler`, `CancelRuler`, the action-button hooks (press, double click, motion, release), `OnKillFocus`, and the draw call in `DrawOverlays` (screen positions with the renderer's floor offset rule, see `ChunkCacheManager`).
- `source/rendering/ui/keyboard_handler.cpp` (Esc), `data/menubar.xml` + `ui/main_menubar.*` + `ui/menubar/menubar_action_manager.cpp` (*Editor > Ruler*, Ctrl+R).
- Tests: `tests/test_tile_distance.cpp`, `tests/test_ruler_gesture.cpp`.

## 2. When to Use It

- *Editor > Ruler* or **Ctrl+R** turns the ruler on. Press the action button on tile A, drag to tile B and release. The label reads, for example, `dx 3  dy -4  |  4 x 5 tiles  |  5.00`: the signed offsets, the inclusive tile box and the straight-line distance. The same text goes to the status bar.
- The result stays on screen until the next press starts a new measurement. **Esc** or Ctrl+R again turns the ruler off and clears it.
- Change floors during a drag to measure across floors: the label then adds `dz`, and each end tile is drawn where the renderer shows its floor (above ground with the fixed offset toward floor 7, underground relative to the viewed floor).
- While the ruler is on it owns the action button in both selection and drawing mode, so nothing is selected or painted. Camera drag, zoom and the context menu keep working.

## 3. Minimal Usage

```cpp
canvas->ToggleRuler();                       // menu / Ctrl+R
ruler.OnButtonDown(Position(x, y, floor));   // action press: start at A
ruler.OnMotion(Position(x, y, floor));       // true when B moved: redraw
std::array<char, 96> buffer {};
const std::string_view label = FormatRulerLabel(MeasureTiles(m.from, m.to), buffer);
```

## 4. Invariants & Pitfalls

- The ruler never changes the map or the selection, so there is no `Action` and no undo step.
- Ctrl+R is a toggle rather than a held key: holding Ctrl during a drag would collide with the Ctrl-click behaviour of the canvas, and the plain letters near it are taken (S toggles spawns).
- A double click while the ruler is on starts a new measurement; without that guard the selection controller would open the properties dialog.
- The press captures the mouse until the release, so the drag keeps following the cursor over tooltips, panels and other windows. Losing focus or capture ends a drag but keeps what was measured, and a motion with the button already up ends a drag whose release went elsewhere.
- Turning the ruler on resets the lasso, the selection controller and the drawing controller, so a drag started before it never resumes on a plain mouse move. Turning it off mid-drag swallows that drag's release, so the selection never sees a release without its press.
- Esc is checked for the ruler first, so turning the ruler off never also clears the selection.
- Tile size on screen is `TILE_SIZE / (zoom * scale_factor)`, the same conversion the lasso outline uses. Line width, font and padding go through `FromDIP`. The label box is clamped to the canvas size passed to `TextRenderer::BeginFrame`.
