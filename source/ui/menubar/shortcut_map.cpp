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

        std::string foldKeyAlias(std::string key)
        {
            static constexpr std::array<std::pair<std::string_view, std::string_view>, 8> aliases {{
                { "DEL", "DELETE" },
                { "ESC", "ESCAPE" },
                { "PGUP", "PAGEUP" },
                { "PGDN", "PAGEDOWN" },
                { "INS", "INSERT" },
                { "RETURN", "ENTER" },
                { "SPC", "SPACE" },
                { "BACK", "BACKSPACE" },
            }};
            for (const auto& [alias, name] : aliases) {
                if (key == alias) {
                    return std::string(name);
                }
            }
            return key;
        }

    } // namespace

    std::string CanonicalShortcut(std::string_view shortcut)
    {
        const std::string text = trim(shortcut);
        if (text.empty()) {
            return {};
        }

        // Split on '+', but a '+' at the end is the key itself ("Ctrl++").
        std::vector<std::string> parts;
        std::string current;
        for (size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (c == '+' && !current.empty()) {
                parts.push_back(trim(current));
                current.clear();
            } else {
                current.push_back(c);
            }
        }
        if (!current.empty()) {
            parts.push_back(trim(current));
        }

        bool ctrl = false;
        bool alt = false;
        bool shift = false;
        std::string key;
        for (const std::string& part : parts) {
            const std::string token = upper(part);
            if (token == "CTRL" || token == "CONTROL") {
                ctrl = true;
            } else if (token == "ALT") {
                alt = true;
            } else if (token == "SHIFT") {
                shift = true;
            } else if (!token.empty()) {
                key = foldKeyAlias(token);
            }
        }
        if (key.empty()) {
            return {};
        }

        std::string result;
        if (ctrl) {
            result += "CTRL+";
        }
        if (alt) {
            result += "ALT+";
        }
        if (shift) {
            result += "SHIFT+";
        }
        return result + key;
    }

    std::string EffectiveShortcut(const ShortcutOverrides& overrides, std::string_view action, std::string_view default_shortcut)
    {
        if (const auto it = overrides.find(std::string(action)); it != overrides.end()) {
            return it->second;
        }
        return std::string(default_shortcut);
    }

    void SetShortcut(ShortcutOverrides& overrides, const std::string& action, const std::string& shortcut, std::string_view default_shortcut)
    {
        if (CanonicalShortcut(shortcut) == CanonicalShortcut(default_shortcut)) {
            overrides.erase(action);
            return;
        }
        overrides[action] = trim(shortcut);
    }

    std::vector<std::vector<std::string>> FindConflicts(const std::vector<CommandShortcut>& commands)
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
                auto& group = groups[static_cast<size_t>(it - keys.begin())];
                if (std::ranges::find(group, command.action) == group.end()) {
                    group.push_back(command.action);
                }
            }
        }
        std::erase_if(groups, [](const std::vector<std::string>& group) { return group.size() < 2; });
        return groups;
    }

    ShortcutOverrides ReadOverrides(const toml::table& root)
    {
        ShortcutOverrides overrides;
        const toml::table* section = root.get_as<toml::table>(kConfigSection);
        if (!section) {
            return overrides;
        }
        for (const auto& [key, value] : *section) {
            if (const auto* text = value.as_string()) {
                overrides[std::string(key.str())] = trim(text->get());
            }
        }
        return overrides;
    }

    void WriteOverrides(toml::table& root, const ShortcutOverrides& overrides)
    {
        if (overrides.empty()) {
            root.erase(kConfigSection);
            return;
        }
        toml::table section;
        for (const auto& [action, shortcut] : overrides) {
            section.insert_or_assign(action, shortcut);
        }
        root.insert_or_assign(kConfigSection, std::move(section));
    }

} // namespace rme::ui::shortcuts
