# Tile Properties minimum width

## 1. Pattern & Key Files
- `source/ui/tile_properties/tile_properties_width.h`: stateless sizing helpers. `WidestSection` (widest property section), `ContainerGridWidth` (container grid width, or the widest row when no container is shown), `SplitterMinWidth` (both pane minimums plus the sash and both borders) and the container grid constants (`kLargeColumns`, `kSmallColumns`, slot sizes, `kWidestRow`).
- `source/ui/tile_properties/tile_properties_panel.cpp`: `UpdateMinSize` measures every right-pane section once, while all are still shown, and sets both pane minimums and the panel minimum.
- `source/ui/tile_properties/container_grid_canvas.cpp`: reports `ContainerGridWidth` as its best size.
- `source/ui/main_frame.cpp`: the AUI pane takes the panel's minimum and re-reads it on `wxEVT_DPI_CHANGED`.
- `source/ui/tile_properties/item_property_panel.cpp`: the item name label wraps to the pane width minus its Theme border, so it never widens the pane. `Wrap(-1)` comes before the new text: `wxStaticText::Wrap` skips a width it already wrapped to.
- Tests: `tests/test_tile_properties_width.cpp`.

## 2. When to Use It
Do:
- Add a section to `right_sizer` before `UpdateMinSize` runs, so its width is measured.
- Keep sizing decisions in `tile_properties_width.h` and test them there.
Don't:
- Don't let a label or control grow with its text (an item name, a long description): wrap it or give it a fixed width.
- Don't size the pane only from the sections shown right now; a hidden section can be shown later without resizing.

## 3. Minimal Usage
```cpp
std::vector<int> widths;
for (wxSizerItem* item : right_sizer->GetChildren()) {
	widths.push_back(item->CalcMin().GetWidth());
}
const int right_min = TilePropertiesWidth::WidestSection(widths);
SetMinSize(wxSize(TilePropertiesWidth::SplitterMinWidth(left_min, right_min, splitter->GetSashSize(), splitter->GetBorderSize()), FromDIP(180)));
```

## 4. Invariants & Pitfalls
- The helpers only compute values; callers apply them to wx windows.
- `kWidestRow` fits a full row of both icon sizes, so switching container icon size never needs a wider pane.
- wxAuiManager keeps the pane minimum in pixels; after a DPI change it must be refreshed from the panel, or the next layout pushes the old size back.
