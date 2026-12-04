# Preview Preferences & Replacer Rule Set Storage

## 1. Pattern & Key Files
- `game/preview_preferences_codec.{h,cpp}` — pure TOML read/write of the in-game preview character (`[preview]` in `config.toml`) and the one-time `preferences.json` import (`rme::preview::ReadFromLegacyJson`).
- `game/preview_preferences.{h,cpp}` — `PreviewPreferences::load()` / `save()`: reads `g_settings.getTable()["preview"]`, imports `<user data>/preferences.json` once when the table is missing, saves through `g_settings.save()`.
- `ui/replace_tool/rule_storage.{h,cpp}` — `rme::replace_tool::RuleStorage`: client folder `<client>/replacer_rules` first, `<user data>/replacer_rules` as fallback.
- `ui/replace_tool/rule_manager.{h,cpp}` — builds the `RuleStorage` for the loaded client on every call.

## 2. When to Use It
Do:
- Keep per-user editor state in `config.toml` tables owned by one class (like `[editor].recent_files`, `[preview]`).
- Store data that names client item ids next to the client, with a user data fallback.
Don't:
- Don't add new JSON files under `wxStandardPaths::GetUserDataDir()` for settings.
- Don't cache the rules folder: the loaded client can change while the editor runs.

## 3. Minimal Usage
```cpp
rme::replace_tool::RuleStorage storage(clientRulesDir, fallbackRulesDir);
const std::filesystem::path dir = storage.PrepareWritableDir(); // empty: nowhere to write
const auto names = storage.ListNames();                          // both folders, each name once
```

## 4. Invariants & Pitfalls
- The client folder is used only when a client is loaded with a configured, existing client path and a probe file can be written there (folders under Program Files fail the probe and fall back).
- A client copy shadows a fallback copy of the same name; deleting a rule set removes every copy so a legacy file does not reappear.
- `preferences.json` is left on disk after the import; it is read again only if `config.toml` loses its `[preview]` table.
