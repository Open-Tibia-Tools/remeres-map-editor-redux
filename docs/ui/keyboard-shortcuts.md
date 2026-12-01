# User Keyboard Shortcuts of Menu Commands

## 1. Pattern & Key Files
- `ui/menubar/shortcut_map.{h,cpp}` — pure, wx-free: canonical key text (`CanonicalShortcut`), conflicts (`FindConflicts`), keys the map canvas uses (`MapKeyUse`, `FindMapKeyClashes`), the dialog filter (`VisibleCommands`), what a key press in the shortcut field does (`DecideCaptureKey`: Esc leaves, Tab moves on, a modifier alone is ignored) and the `[shortcuts]` section of config.toml (`ReadOverrides`, `DiffOverrides`, `ApplyChanges`, `CopySavedSection`). Tested in `tests/test_shortcut_map.cpp`.
- `ui/main_menubar.{h,cpp}` — reads the overrides at load, puts them on the menu items (`ApplyShortcutOverrides`) and saves the dialog's changes.
- `ui/dialogs/keyboard_shortcuts_dialog.{h,cpp}` — File > Keyboard Shortcuts...; edits a copy of the overrides. Gets `ShortcutCommand`s, so its header needs only `shortcut_map.h`.
- Defaults stay in `data/menubar.xml` (`hotkey=`); only the user's changes go to config.toml, keyed by the menu action.

## 2. When to Use It
Do:
- Give a new menu command its default in `menubar.xml`; it appears in the dialog by itself.
- Compare shortcuts through `CanonicalShortcut`: wxWidgets writes "Page Up" and "Num +" but also reads "PgUp" and "KP_Add".
- Keep `MapKeyUse` in step with the switch in `rendering/ui/keyboard_handler.cpp`.
Don't:
- Don't write the whole `[shortcuts]` table back; save only `DiffOverrides(before, after)` through `Settings::saveWith`.
- Don't edit `[shortcuts]` in memory and call `save()`: `Settings::IO(SAVE)` replaces the section with the one on disk.
- Don't add wxWidgets types to `shortcut_map.h`.

## 3. Minimal Usage
```cpp
const auto changes = shortcuts::DiffOverrides(loaded, dialog.GetOverrides());
// Every save first takes [shortcuts] from disk (CopySavedSection), then runs the edit.
g_settings.saveWith([&changes](toml::table& root) {
	shortcuts::ApplyChanges(root, changes);
}); // atomic, see docs/util/atomic-file-write.md
```

## 4. Invariants & Pitfalls
- An empty override means "no shortcut"; a missing one means "use the default". `SetShortcut` drops an override equal to the default.
- Entries `ReadOverrides` ignores (not text, or `[shortcuts]` not a table) and texts wxWidgets cannot read are reported as load warnings and stay in config.toml. A non-table `[shortcuts]` is replaced only when a shortcut must be stored.
- A menu accelerator wins over the map canvas, so a shortcut on a key from `MapKeyUse` takes that key from the map; the dialog warns and asks before saving, for shortcuts changed in the dialog. Shared shortcuts are reported on every OK, also ones saved before.
- Keys handled only by the canvas and Lua script shortcuts are not editable here.
