# Themed Config Controls & ClientConfigDraft Pattern

## 1. Pattern & Key Files
- `ui/controls/section_box.h/.cpp`: Native `wxStaticBoxSizer` form section (`SectionBox`, `LabelAlign::Right`/`Left`) with 2-column `AddFormRow`/`AddFormSizerRow` (forwarding optional hover tooltips to both label and control), `SetRowVisible`, interleaved `AddFullRow`/`AddFullSizerRow`, and theme refresh on `Theme::Role::Surface`.
- `ui/controls/segmented_control.h/.cpp`: Pill selector (`SegmentedControl`, fires `EVT_SEGMENTED_CONTROL_CHANGED`) using `Theme::Role::Accent` + `PickBestContrastCandidate`.
- `ui/controls/path_picker_row.h/.cpp`: Expanding `wxTextCtrl` + browse button (`PathPickerRow`, fires `EVT_PATH_PICKER_CHANGED` / `EVT_PATH_PICKER_COMMITTED`) with `SetFallbackDirHint`.
- `ui/controls/field_highlight_controller.h/.cpp`: `55 ms` `wxTimer` pulsing accent highlight → `SavedGreen` on Apply/Save (`FieldHighlightController`) with per-control `HighlightStyle` (`BackgroundTint`, `BorderFrame` wrapper for `wxChoice`, `StaticLabelText` for checkboxes, `AccentPulse` for vivid `PrimaryButton`-to-brighter-`Accent`/`AccentHover` CTA icon buttons).
- `ui/controls/color_swatch_button.h/.cpp` & `ui/controls/status_badge.h/.cpp`: Checkerboard RGBA swatch picker (`ColorSwatchButton`) and semantic footer badge (`StatusBadge`).
- `ui/controls/choice_wheel_guard.h`: Scroll-safe dropdown guard (`DisableMouseWheelOnDropdown`) that blocks wheel value changes on `wxChoice`/`wxComboBox` and forwards wheel scrolling to the nearest scrollable ancestor `wxScrolledWindow`.
- `app/client_config/client_config_types.h`, `client_asset_resolver.h/.cpp`, `saved_clients_store.h/.cpp`: Zero-wx pure C++23 Decide & 3-TOML persistence layer (`ClientConfigDraft`, `ResolveClientAssets`, `ValidateClientDrafts`, `saved_clients.toml` user store, read-only `data/clients.toml` catalog, one-time `config.toml["clients"]` migration).
- `app/preferences/overlay_defaults.h`, `preferences_model.h/.cpp`: Zero-wx shared overlay defaults and preference conversions.

## 2. When to Use It
Do:
- Edit `ClientConfigDraft` / `PreferenceDraft` snapshots in UI dialogs and commit to `ClientVersion` / `g_settings` only on `Apply`/`Save` (`Application::Unload()` auto-saves `ClientVersion::saveVersions()`).
- Keep domain resolvers (`client_asset_resolver`, `preferences_model`, `overlay_defaults.h`) free of `<wx/...>` so Catch2 suites link without wxWidgets.
- Implement `RefreshTheme()` on custom-painted controls and read colors via `Theme::Get(Theme::Role::...)` + `FromDIP(...)`; create children of `SectionBox` with `sec->Host()` (`wxStaticBox*`).
Don't:
- Don't call `ClientVersion::setClientPath`/`addVersion` during path detection or preview; don't call `g_settings.setDefaults()` on Preferences Restore Defaults (it wipes layouts/hotkeys/client defaults).

## 3. Minimal C++ Usage
```cpp
auto sec = std::make_unique<rme::ui::controls::SectionBox>(parent, "Identity", 125);
auto* seg = new rme::ui::controls::SegmentedControl(sec->Host());
seg->AddItem("OTB"); seg->AddItem("SRV"); seg->AddItem("DAT"); seg->AddItem("PROTO");
sec->AddFormRow("Item Data Source:", seg, false);
auto* root = new wxBoxSizer(wxVERTICAL);
root->Add(sec->Sizer(), wxSizerFlags().Expand());
parent->SetSizer(root);
```

## 4. Invariants & Pitfalls
- Create all child wx controls with raw `new` (parent-owned, with `sec->Host()` inside `SectionBox`), and stop `wxTimer` in `~FieldHighlightController()` using `wxWeakRef` guards in `wxEVT_DESTROY`.
- Pass `Theme::Get(Theme::Role::Text)` (or `TextOnAccent` for primary buttons) when loading SVG assets via `IMAGE_MANAGER.GetBitmapBundle` / `GetBitmap` (both tint multi-DPI frames via `TintImage`), and re-tint them inside `RefreshTheme()`.
- For themed `wxDataViewListCtrl` master-detail tables (e.g. `ClientConfigDialog`), associate a `wxDataViewListStore` subclass overriding `GetAttrByRow` **before** `AppendColumn` and render cells via `wxDataViewCustomRenderer` (`GetSize()` returning `wxSize(-1, -1)`, `wxS("bool")` for toggle columns, horizontal clip expansion across inter-column padding + `state & ~wxDATAVIEW_CELL_SELECTED` in `RenderText`) with `Theme::Role::Accent` / `TextOnAccent` so active rows stay bright blue even when focus leaves the table.
- Run `ClientAssetDetector::detect` on an isolated `ClientVersion` snapshot in a worker `std::thread` guarded by `request_id` + `std::shared_ptr<std::atomic<bool>>` alive flag (never pass `wxWeakRef` into `std::thread`; dispatch back via `wxTheApp->CallAfter`). Use `FileName::DirName(...)` and `std::filesystem::path` for relative subpath joins (vcpkg wxWidgets `debug-support` asserts on `/` in `wxFileName(dir, name)`).
- Use `DisableMouseWheelOnDropdown(choice)` for every `wxChoice`/`wxComboBox` placed inside a `wxScrolledWindow` so scrolling over dropdowns never mutates values or stalls page scrolling.
- Preserve `PALETTE_DYNAMIC_STYLE = "listbox"` via `ResolvePaletteStyleForPersistence` when saving `PALETTE_TILE_SIZE`.
