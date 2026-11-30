# Preferences Dialog Tabs & Apply Service

## 1. Pattern & Key Files
- `app/preferences/preferences_model.{h,cpp}`: pure `PreferenceDraft` (field defaults), conversions, `ComputePreferenceApplyEffects`.
- `ui/dialogs/preferences/preferences_tab.h`: `PreferencesTab` interface (`Page`, `Populate`, `ReadInto`, `RefreshTheme`, `OnSaved`).
- `ui/dialogs/preferences/preferences_*_tab.{h,cpp}`: one class per notebook page; owns its controls via `PreferencesPage`.
- `ui/dialogs/preferences/preferences_widgets.{h,cpp}`: `AddCheckBoxRow`, `MakeChoice`, `MakeSpin`, `PreferencesPage` (scroll page + SectionBoxes).
- `ui/dialogs/preferences/preferences_apply_service.{h,cpp}`: `LoadDraft` / `WriteDraftToSettings`, rollback of written keys on a failed save, side effects.
- `ui/dialogs/preferences/preferences_dialog.{h,cpp}`: notebook, footer buttons, baseline draft, fan-out to tabs and service.

## 2. When to Use It
Do:
- Add a setting as a draft field: default in `PreferenceDraft`, UI in the owning tab, I/O in the service.
- Put new decision logic (mappings, "did it change" rules) in `preferences_model` with a Catch2 test.
Don't:
- Don't read or write `g_settings` from a tab, and don't trigger runtime effects (`g_gui`, VSync, theme) outside the service.

## 3. Minimal Usage (adding `bool fooEnabled`)
```cpp
FOO_ENABLED,                                                         // Config::Key enum (app/settings.h)
Bool(FOO_ENABLED, false);                                            // Settings::IO, its config.toml section
bool fooEnabled = false;                                             // PreferenceDraft (same default)
m_fooChk = AddCheckBoxRow(sec, "Enable foo", "Tooltip.");            // tab constructor
m_fooChk->SetValue(draft.fooEnabled);                                // tab Populate
draft.fooEnabled = m_fooChk->GetValue();                             // tab ReadInto
draft.fooEnabled = g_settings.getBoolean(Config::FOO_ENABLED);       // service LoadDraft
out.Int(Config::FOO_ENABLED, draft.fooEnabled);                      // service WriteDraftToSettings
```

## 4. Invariants & Pitfalls
- Without the `Settings::IO` entry the key is never written to or read from config.toml: Apply works in memory only.
- Write every key through `out` (`SettingsRollback`, `app/preferences/settings_rollback.h`): it records the old value, and
  a failed `g_settings.save()` restores each written key (`WriteAndSaveOrRollBack`). Never call `g_settings.set*` there.
- Range rules for loaded values live in `SanitizeLoadedDraft`, the palette style for saving in `NormalizePaletteForSave`
  (`preferences_model.h`, tested in `tests/test_preferences_model.cpp`).
- If the setting needs a runtime reaction, add a flag to `PreferenceApplyEffects` and handle it in `PreferencesApplyService::Apply`.
- Tabs keep only state needed to round-trip lossy controls (loaded palette style, exact overlay alpha) and rebase it in `OnSaved`.
- `ReadInto` writes only the fields its tab owns; `paletteTileSize` is derived by the service at save time.
- Keep setting key names and the config.toml format unchanged; tabs use `Theme` roles, never hardcoded colors.
