# Enum Key Helpers (Config::Key, MenuBar::ActionID, hotkey slots)

## 1. Pattern & Key Files
- `source/app/settings.h` — `enum class Config::Key` and `Config::Index(key)`: the key's slot in the settings store; `Config::LAST` is the key count.
- `source/app/settings.cpp` — every getter and setter rejects `key >= Config::LAST`.
- `source/ui/main_menubar.h` — `enum class MenuBar::ActionID`, `MenuBar::Offset(id)` (wx menu id = `MAIN_FRAME_MENU + Offset(id)`) and `MenuBar::FloorAction(floor)` (`FLOOR_0` .. `FLOOR_15`).
- `source/editor/hotkey_manager.{h,cpp}` — `HotkeyManager::SettingsKey(slot)`: `HOTKEY_0` .. `HOTKEY_9`, `std::nullopt` outside 0..9.
- Tests: `tests/test_settings_menu_keys.cpp` (linked into `test_magic_wand_plan`).

## 2. When to Use It
Do:
- Convert through these helpers wherever a key or action becomes a number (store index, wx id) or a number becomes one (floor, hotkey slot).
- Add a `static_assert` next to any helper that relies on consecutive enumerators.
Don't:
- Don't `static_cast` keys or actions to integers in callers, and don't reorder `HOTKEY_*` or `FLOOR_*`.
- Don't bound-check with `> Config::LAST`; `LAST` itself is outside the store.

## 3. Minimal Usage
```cpp
const DynamicValue& value = store[Config::Index(key)];
frame->Bind(wxEVT_MENU, handler, this, MAIN_FRAME_MENU + MenuBar::Offset(MenuBar::SHOW_PALETTE));
CheckItem(MenuBar::FloorAction(g_gui.GetCurrentFloor()), true);
if (const auto key = HotkeyManager::SettingsKey(slot)) {
	g_settings.setString(*key, text);
}
```

## 4. Invariants & Pitfalls
- `HOTKEY_0..9` and `FLOOR_0..15` are consecutive; the `static_assert`s in `hotkey_manager.cpp` and `main_menubar.h` stop a reorder at compile time.
- `FloorAction` expects a floor 0..15; the editor's current floor is always in range.
- The settings file stores keys by name (`toLower(#key)` in `Settings::IO`), not by `Config::Index`, so adding or moving a key keeps saved settings valid.
