# Welcome Screen Geometry, Contrast & Recent Maps Pattern

## 1. Pattern & Key Files
- Pure domain (`Decide`): `source/ui/welcome/startup_recent_store.h`, `source/ui/welcome/startup_map_presentation.h`, `source/ui/welcome/startup_value_fit.h`.
- History storage: `source/ui/managers/recent_files_manager.h`, `source/ui/managers/recent_files_manager.cpp`.
- UI surface (`Apply`): `source/ui/welcome_dialog.cpp`, `source/ui/welcome/startup_card.cpp`, `source/ui/welcome/startup_list_box.cpp`, `source/ui/welcome/startup_button.cpp`, `source/ui/welcome/startup_info_panel.cpp`.

## 2. When to Use It
Do:
- Keep `StartupRecentStore` (`100` entries) decoupled from `wxFileHistory` (`10` slots bound by `MainMenuBar` `i < 10`) via `SyncFileHistoryMenu()`.
- Align `header_card`, 4 equal middle cards (`wxSizerFlags(1)`), `footer_divider` (`1 px`), and `footer_panel` on a single `FromDIP(12)` outer grid with `FromDIP(8)` corner radii.
- Pass `Theme::Get(tint_role)` via `SetIconAsset(...)` / `GetIconBitmap(..., tint)` and resolve selection foregrounds with `PickBestContrastCandidate`.

Don't:
- Do not mix `PanelBackground` inset boxes inside `RaisedSurface` cards or bind `RecentFilesManager` directly to `wxFileHistory` caps.
- Do not import `<wx/...>` into `startup_recent_store.h` or `startup_map_presentation.h`.

## 3. Minimal Snippet
```cpp
m_new_map_button->SetIconAsset(ICON_NEW);
const auto chosen = SelectStartupClientIndex(candidates, major, minor, manualIdx, m_match_mode);
m_status_badge->SetStatus(BuildCompatibilityMessage(), severity);
```

## 4. Invariants & Pitfalls
- Map `StartupListBox` filtered rows back to `m_recent_maps` indices via `VisibleIndexToModelIndex` so search filtering never shifts selection.
- Call `RefreshTheme()` on `WelcomeDialog` after `PreferencesDialog` returns so theme changes re-tint icons and cards immediately.
