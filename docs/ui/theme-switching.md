# Theme switching at runtime: all or nothing, never half dark

## 1. Pattern & Key Files

- `source/ui/theme.{h,cpp}`: `Theme::setType` returns `ThemeSwitchOutcome` (Applied / Unchanged / RestartRequired). `Theme::Get` and `Theme::IsDark` follow the theme the open windows show (`applied_dark`), not the live system value. `EVT_THEME_CHANGED` is sent to every open window after a live switch.
- `source/ui/theme_recolor.{h,cpp}`: pure. `DecideThemeSwitch`, `DecideToolkitAppearance`, `BuildThemeRecolorMap` (each role's old colour to its new colour; colours shared by roles that now differ are left alone).
- `source/app/preferences/interface_page.cpp`: shows "The new theme will be used after restarting the editor." for RestartRequired.
- `source/app/application.cpp`: forwards `wxEVT_SYS_COLOUR_CHANGED` to `Theme::OnSystemAppearanceChanged` (System theme).
- Tests: `tests/test_theme_recolor.cpp`.

## 2. When to Use It

- wxWidgets 3.3 on MSW refuses `wxApp::SetAppearance` once a top-level window exists (`CannotChange`), and does not re-theme existing native windows when the OS switches. Re-colouring only custom-painted parts there is what produced the half-dark/half-light UI of #1165, so on MSW a switch is saved and applied at the next start, and the whole UI keeps one theme until then.
- Where the toolkit can switch live (GTK, macOS), `Theme` maps every explicitly set background/foreground colour (`UseBgCol`, `UseForegroundColour`) from the old role colour to the new one in every top-level window and child, sends `EVT_THEME_CHANGED`, then refreshes every window (NanoVG and custom-painted controls read `Theme::Get` while painting).
- A control that caches more than plain colours (icons tinted with Theme colours, art providers, bitmaps) binds `EVT_THEME_CHANGED` and re-applies; `TilesetGridToolbar`, `PaletteSearchCtrl`, `LuaScriptsWindow` and `BrushPalettePanel` do (`ApplyTheme`).

## 3. Minimal Usage

```cpp
ApplyTheme();
Bind(EVT_THEME_CHANGED, [this](wxCommandEvent& event) {
	event.Skip();
	ApplyTheme(); // re-tint icons; plain Theme colours were already moved
});
```

## 4. Invariants & Pitfalls

- Never call `MSWEnableDarkMode` after the first window exists: windows created later would be dark next to light ones.
- `Theme::setType` (its `RequestAppearance`) is the only caller of `wxApp::SetAppearance`. On MSW, System is resolved once to Dark or Light (`DecideToolkitAppearance`): wx's System there is `DarkMode_Auto`, and dialogs opened after an OS switch would follow the OS while the open windows do not.
- Read colours through `Theme::Get` at paint time; a colour copied into a member is only fixed by the recolour map if it is set on a window.
- A colour two roles share in one theme but not in the other cannot be mapped back to its role; give roles distinct colours or re-apply them in `EVT_THEME_CHANGED`.
- Follow-ups from the #1165 audit: hardcoded `nvgRGBA` colours in palettes, indicators and drawers (106 call sites in 25 files on master) should move to `Theme::Role`s; per-HWND dark title bars would allow a live switch on MSW only if wxWidgets gains support for re-theming native controls.
