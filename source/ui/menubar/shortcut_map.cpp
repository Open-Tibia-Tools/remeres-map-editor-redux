// SPDX-License-Identifier: MIT
#include "ui/menubar/shortcut_map.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

namespace rme::ui::shortcuts {

    namespace {

        std::string upper(std::string_view text)
        {
            std::string result(text);
            std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            return result;
        }

        std::string trim(std::string_view text)
        {
            const auto first = text.find_first_not_of(" \t");
            if (first == std::string_view::npos) {
                return {};
            }
            const auto last = text.find_last_not_of(" \t");
            return std::string(text.substr(first, last - first + 1));
        }

        // One spelling per key: wxWidgets writes some keys with spaces ("Page Up",
        // "Num +") and reads several aliases ("PgUp", "KP_Prior").
        std::string foldKeyName(std::string key)
        {
            std::erase(key, ' ');
            if (key == "NUMLOCK") {
                return "NUM_LOCK";
            }
            if (key == "SCROLLLOCK") {
                return "SCROLL_LOCK";
            }
            if (key.size() > 3 && key.starts_with("NUM") && key[3] != '_') {
                key = "KP_" + key.substr(3);
            }
            static constexpr std::array<std::pair<std::string_view, std::string_view>, 20> aliases {{
                { "DEL", "DELETE" },
                { "ESC", "ESCAPE" },
                { "PGUP", "PAGEUP" },
                { "PGDN", "PAGEDOWN" },
                { "INS", "INSERT" },
                { "RETURN", "ENTER" },
                { "SPC", "SPACE" },
                { "BACK", "BACKSPACE" },
                { "KP_PRIOR", "KP_PAGEUP" },
                { "KP_NEXT", "KP_PAGEDOWN" },
                { "KP_+", "KP_ADD" },
                { "KP_-", "KP_SUBTRACT" },
                { "KP_*", "KP_MULTIPLY" },
                { "KP_/", "KP_DIVIDE" },
                { "KP_.", "KP_DECIMAL" },
                { "KP_=", "KP_EQUAL" },
                { "KP_,", "KP_SEPARATOR" },
                { "KP_DEL", "KP_DELETE" },
                { "KP_INS", "KP_INSERT" },
                { "KP_RETURN", "KP_ENTER" },
            }};
            for (const auto& [alias, name] : aliases) {
                if (key == alias) {
                    return std::string(name);
                }
            }
            return key;
        }

        struct ParsedShortcut {
            bool ctrl = false;
            bool alt = false;
            bool shift = false;
            std::string key; // folded key name, never empty
        };

        std::optional<ParsedShortcut> parseShortcut(std::string_view shortcut)
        {
            const std::string text = trim(shortcut);
            if (text.empty()) {
                return std::nullopt;
            }

            // Split on '+' and '-' as wxWidgets does. A separator right after
            // another one is the key itself ("Ctrl++", "Ctrl+-"), and "Num +"
            // is the name of one key.
            std::vector<std::string> parts;
            std::string current;
            for (const char c : text) {
                const bool separator = (c == '+' || c == '-') && !trim(current).empty() && upper(trim(current)) != "NUM";
                if (separator) {
                    parts.push_back(trim(current));
                    current.clear();
                } else {
                    current.push_back(c);
                }
            }
            if (!trim(current).empty()) {
                parts.push_back(trim(current));
            }

            ParsedShortcut parsed;
            for (const std::string& part : parts) {
                const std::string token = upper(part);
                // RawCtrl is Ctrl on Windows and Linux, the platforms this editor builds for.
                if (token == "CTRL" || token == "CONTROL" || token == "RAWCTRL") {
                    parsed.ctrl = true;
                } else if (token == "ALT") {
                    parsed.alt = true;
                } else if (token == "SHIFT") {
                    parsed.shift = true;
                } else {
                    parsed.key = foldKeyName(token);
                }
            }
            if (parsed.key.empty()) {
                return std::nullopt;
            }
            return parsed;
        }

        bool containsNoCase(std::string_view text, std::string_view needle)
        {
            return upper(text).find(upper(needle)) != std::string::npos;
        }

        // Which modifiers KeyboardHandler::OnKeyDown accepts with a key.
        enum class ModifierRule {
            Any,
            None,
            WithCtrl,
            WithoutCtrl,
            WithoutCtrlOrAlt,
        };

        struct MapKey {
            std::string_view key;
            ModifierRule modifiers;
            std::string_view use;
        };

        // Mirrors the switch in rendering/ui/keyboard_handler.cpp.
        constexpr std::array kMapKeys {
            MapKey { "PAGEUP", ModifierRule::Any, "goes one floor up" },
            MapKey { "KP_ADD", ModifierRule::Any, "goes one floor up" },
            MapKey { "PAGEDOWN", ModifierRule::Any, "goes one floor down" },
            MapKey { "KP_SUBTRACT", ModifierRule::Any, "goes one floor down" },
            MapKey { "KP_MULTIPLY", ModifierRule::Any, "zooms the map" },
            MapKey { "KP_DIVIDE", ModifierRule::Any, "zooms the map" },
            MapKey { "[", ModifierRule::Any, "makes the brush bigger" },
            MapKey { "+", ModifierRule::Any, "makes the brush bigger" },
            MapKey { "]", ModifierRule::Any, "makes the brush smaller" },
            MapKey { "-", ModifierRule::Any, "makes the brush smaller" },
            MapKey { "UP", ModifierRule::Any, "scrolls the map" },
            MapKey { "DOWN", ModifierRule::Any, "scrolls the map" },
            MapKey { "LEFT", ModifierRule::Any, "scrolls the map" },
            MapKey { "RIGHT", ModifierRule::Any, "scrolls the map" },
            MapKey { "KP_UP", ModifierRule::Any, "scrolls the map" },
            MapKey { "KP_DOWN", ModifierRule::Any, "scrolls the map" },
            MapKey { "KP_LEFT", ModifierRule::Any, "scrolls the map" },
            MapKey { "KP_RIGHT", ModifierRule::Any, "scrolls the map" },
            MapKey { "SPACE", ModifierRule::WithCtrl, "refreshes the doodad preview" },
            MapKey { "SPACE", ModifierRule::WithoutCtrl, "switches between drawing and selection" },
            MapKey { "TAB", ModifierRule::None, "selects with the magic wand while held" },
            MapKey { "DELETE", ModifierRule::Any, "deletes the selection" },
            MapKey { "Z", ModifierRule::WithoutCtrlOrAlt, "rotates the selection or changes the brush variation" },
            MapKey { "X", ModifierRule::WithoutCtrlOrAlt, "rotates the selection or changes the brush variation" },
            MapKey { "Q", ModifierRule::Any, "selects the previous brush" },
            MapKey { "D", ModifierRule::Any, "fills ground on Ctrl+click while held" },
            MapKey { "ESCAPE", ModifierRule::Any, "clears the selection" },
        };

        bool modifiersMatch(ModifierRule rule, const ParsedShortcut& shortcut)
        {
            switch (rule) {
                case ModifierRule::Any:
                    return true;
                case ModifierRule::None:
                    return !shortcut.ctrl && !shortcut.alt && !shortcut.shift;
                case ModifierRule::WithCtrl:
                    return shortcut.ctrl;
                case ModifierRule::WithoutCtrl:
                    return !shortcut.ctrl;
                case ModifierRule::WithoutCtrlOrAlt:
                    return !shortcut.ctrl && !shortcut.alt;
            }
            return false;
        }

    } // namespace

    std::string CanonicalShortcut(std::string_view shortcut)
    {
        const std::optional<ParsedShortcut> parsed = parseShortcut(shortcut);
        if (!parsed) {
            return {};
        }
        std::string result;
        if (parsed->ctrl) {
            result += "CTRL+";
        }
        if (parsed->alt) {
            result += "ALT+";
        }
        if (parsed->shift) {
            result += "SHIFT+";
        }
        return result + parsed->key;
    }

    std::string EffectiveShortcut(const ShortcutOverrides& overrides, std::string_view action, std::string_view default_shortcut)
    {
        if (const auto it = overrides.find(action); it != overrides.end()) {
            return it->second;
        }
        return std::string(default_shortcut);
    }

    void SetShortcut(ShortcutOverrides& overrides, std::string_view action, std::string_view shortcut, std::string_view default_shortcut)
    {
        if (CanonicalShortcut(shortcut) == CanonicalShortcut(default_shortcut)) {
            if (const auto it = overrides.find(action); it != overrides.end()) {
                overrides.erase(it);
            }
            return;
        }
        overrides.insert_or_assign(std::string(action), trim(shortcut));
    }

    void ResetToDefaults(ShortcutOverrides& overrides, std::span<const std::string> actions)
    {
        for (const std::string& action : actions) {
            overrides.erase(action);
        }
    }

    std::vector<std::vector<std::string>> FindConflicts(std::span<const CommandShortcut> commands)
    {
        std::vector<std::string> keys;
        std::vector<std::vector<std::string>> groups;
        for (const CommandShortcut& command : commands) {
            const std::string key = CanonicalShortcut(command.shortcut);
            if (key.empty()) {
                continue;
            }
            const auto it = std::ranges::find(keys, key);
            if (it == keys.end()) {
                keys.push_back(key);
                groups.push_back({ command.action });
            } else {
                auto& group = groups[static_cast<std::size_t>(it - keys.begin())];
                if (std::ranges::find(group, command.action) == group.end()) {
                    group.push_back(command.action);
                }
            }
        }
        std::erase_if(groups, [](const std::vector<std::string>& group) { return group.size() < 2; });
        return groups;
    }

    std::optional<std::string_view> MapKeyUse(std::string_view shortcut)
    {
        const std::optional<ParsedShortcut> parsed = parseShortcut(shortcut);
        if (!parsed) {
            return std::nullopt;
        }
        if (parsed->key.size() == 1 && parsed->key[0] >= '0' && parsed->key[0] <= '9') {
            return parsed->ctrl ? std::string_view("stores a brush or position hotkey") : std::string_view("uses a brush or position hotkey");
        }
        for (const MapKey& map_key : kMapKeys) {
            if (map_key.key == parsed->key && modifiersMatch(map_key.modifiers, *parsed)) {
                return map_key.use;
            }
        }
        return std::nullopt;
    }

    std::vector<MapKeyClash> FindMapKeyClashes(const ShortcutChanges& changes)
    {
        std::vector<MapKeyClash> clashes;
        for (const auto& [action, shortcut] : changes) {
            if (!shortcut) {
                continue;
            }
            if (const auto use = MapKeyUse(*shortcut)) {
                clashes.push_back(MapKeyClash { .action = action, .shortcut = *shortcut, .map_use = std::string(*use) });
            }
        }
        return clashes;
    }

    std::vector<std::size_t> VisibleCommands(std::span<const ListedCommand> commands, std::string_view needle, std::optional<std::string_view> keep_action)
    {
        std::vector<std::size_t> visible;
        for (std::size_t i = 0; i < commands.size(); ++i) {
            const ListedCommand& command = commands[i];
            const bool kept = keep_action && command.action == *keep_action;
            if (kept || needle.empty() || containsNoCase(command.menu_path, needle) || containsNoCase(command.shortcut, needle)) {
                visible.push_back(i);
            }
        }
        return visible;
    }

    CaptureKeyAction DecideCaptureKey(const CapturedKey& key) noexcept
    {
        if (key.is_escape && !key.ctrl && !key.alt && !key.shift) {
            return CaptureKeyAction::LeaveField;
        }
        if (key.is_tab && !key.ctrl && !key.alt) {
            return CaptureKeyAction::PassOn;
        }
        if (key.is_modifier || !key.has_name) {
            return CaptureKeyAction::Ignore;
        }
        return CaptureKeyAction::Capture;
    }

    ReadResult ReadOverrides(const toml::table& root)
    {
        ReadResult result;
        const toml::node* node = root.get(kConfigSection);
        if (!node) {
            return result;
        }
        const toml::table* section = node->as_table();
        if (!section) {
            result.warnings.push_back("[shortcuts] in config.toml is not a table; the default keyboard shortcuts are used, and saving shortcuts replaces it. Fix or remove it in config.toml.");
            return result;
        }
        for (const auto& [key, value] : *section) {
            if (const auto* text = value.as_string()) {
                result.overrides[std::string(key.str())] = trim(text->get());
            } else {
                result.warnings.push_back("Keyboard shortcut for " + std::string(key.str()) + " in config.toml is not text; the default is used. Fix or remove it in config.toml.");
            }
        }
        return result;
    }

    std::vector<std::string> DropInvalidShortcuts(ShortcutOverrides& overrides, const std::function<bool(const std::string&)>& is_valid)
    {
        std::vector<std::string> warnings;
        std::erase_if(overrides, [&](const auto& entry) {
            const auto& [action, shortcut] = entry;
            if (shortcut.empty() || is_valid(shortcut)) {
                return false;
            }
            warnings.push_back("Invalid keyboard shortcut '" + shortcut + "' for " + action + " in config.toml; the default is used. Fix or remove it in config.toml.");
            return true;
        });
        return warnings;
    }

    ShortcutChanges DiffOverrides(const ShortcutOverrides& before, const ShortcutOverrides& after)
    {
        ShortcutChanges changes;
        for (const auto& [action, shortcut] : after) {
            const auto it = before.find(action);
            if (it == before.end() || it->second != shortcut) {
                changes[action] = shortcut;
            }
        }
        for (const auto& [action, shortcut] : before) {
            if (!after.contains(action)) {
                changes[action] = std::nullopt;
            }
        }
        return changes;
    }

    void ApplyChanges(toml::table& root, const ShortcutChanges& changes)
    {
        toml::table* section = root.get_as<toml::table>(kConfigSection);
        if (!section) {
            const bool stores_any = std::ranges::any_of(changes, [](const auto& change) { return change.second.has_value(); });
            if (!stores_any) {
                // Nothing to store; a [shortcuts] value that is not a table stays as it is.
                return;
            }
            root.insert_or_assign(kConfigSection, toml::table {});
            section = root.get_as<toml::table>(kConfigSection);
        }
        for (const auto& [action, shortcut] : changes) {
            if (shortcut) {
                section->insert_or_assign(action, *shortcut);
            } else {
                section->erase(action);
            }
        }
        if (section->empty()) {
            root.erase(kConfigSection);
        }
    }

    void CopySavedSection(toml::table& root, const toml::table& saved)
    {
        const toml::node* node = saved.get(kConfigSection);
        if (!node) {
            root.erase(kConfigSection);
            return;
        }
        node->visit([&root](const auto& value) { root.insert_or_assign(kConfigSection, value); });
    }

} // namespace rme::ui::shortcuts
