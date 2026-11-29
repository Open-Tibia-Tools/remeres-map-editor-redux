# Preferences Dialog Tabs & Apply Service

## 1. Pattern & Key Files
- `app/preferences/preferences_model.{h,cpp}`: pure `PreferenceDraft` (field defaults), conversions, `ComputePreferenceApplyEffects`.
- `ui/dialogs/preferences/preferences_tab.h`: `PreferencesTab` interface (`Page`, `Populate`, `ReadInto`, `RefreshTheme`, `OnSaved`).
- `ui/dialogs/preferences/preferences_*_tab.{h,cpp}`: one class per notebook page; owns its controls via `PreferencesPage`.
- `ui/dialogs/preferences/preferences_widgets.{h,cpp}`: `AddCheckBoxRow`, `MakeChoice`, `MakeSpin`, `PreferencesPage` (scroll page + SectionBoxes).
- `ui/dialogs/preferences/preferences_apply_service.{h,cpp}`: `LoadDraft` / `WriteDraftToSettings`, snapshot rollback, side effects.
- `ui/dialogs/preferences/preferences_dialog.{h,cpp}`: notebook, footer buttons, baseline draft, fan-out to tabs and service.

## 2. When to Use It
Do:
- Add a setting as a draft field: default in `PreferenceDraft`, UI in the owning tab, I/O in the service.
- Put new decision logic (mappings, "did it change" rules) in `preferences_model` with a Catch2 test.
Don't:
- Don't read or write `g_settings` from a tab, and don't trigger runtime effects (`g_gui`, VSync, theme) outside the service.

## 3. Minimal Usage (adding `bool fooEnabled`)
```cpp
bool fooEnabled = false;                                             // PreferenceDraft (model default)
m_fooChk = AddCheckBoxRow(sec, "Enable foo", "Tooltip.");            // tab constructor
m_fooChk->SetValue(draft.fooEnabled);                                // tab Populate
draft.fooEnabled = m_fooChk->GetValue();                             // tab ReadInto
draft.fooEnabled = g_settings.getBoolean(Config::FOO_ENABLED);       // service LoadDraft
g_settings.setInteger(Config::FOO_ENABLED, draft.fooEnabled);        // service WriteDraftToSettings
Config::FOO_ENABLED,                                                 // service kSnapshotIntKeys (size + 1)
```

## 4. Invariants & Pitfalls
- Every key written by `WriteDraftToSettings` must be in a `kSnapshot*Keys` array (or `kOverlaySettingKeys`), or a failed
  `g_settings.save()` leaves it changed in memory.
- If the setting needs a runtime reaction, add a flag to `PreferenceApplyEffects` and handle it in `PreferencesApplyService::Apply`.
- Tabs keep only state needed to round-trip lossy controls (loaded palette style, exact overlay alpha) and rebase it in `OnSaved`.
- `ReadInto` writes only the fields its tab owns; `paletteTileSize` is derived by the service at save time.
- Keep setting key names and the config.toml format unchanged; tabs use `Theme` roles, never hardcoded colors.
