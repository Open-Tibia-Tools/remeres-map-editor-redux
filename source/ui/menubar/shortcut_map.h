// SPDX-License-Identifier: MIT
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <toml++/toml.h>

// Keyboard shortcuts of the menu commands that the user changed (Edit >
// Keyboard Shortcuts...). The defaults stay in data/menubar.xml; only the
// changes are kept, in the [shortcuts] section of config.toml, keyed by the
// menu action name. Free of wxWidgets, so it can be unit-tested.
namespace rme::ui::shortcuts {

    inline constexpr std::string_view kConfigSection = "shortcuts";

    /// Action name -> shortcut as wxWidgets reads it ("Ctrl+Shift+K", "F9").
    /// An empty shortcut means the user removed the default one.
    using ShortcutOverrides = std::map<std::string, std::string>;

    /// The same key combination written one way: modifiers in the order
    /// Ctrl, Alt, Shift, key names upper case, common aliases folded
    /// ("Del" and "Delete"). Empty for an empty or modifier-only text.
    [[nodiscard]] std::string CanonicalShortcut(std::string_view shortcut);

    /// The shortcut a command uses: the user's change if there is one, else the default.
    [[nodiscard]] std::string EffectiveShortcut(const ShortcutOverrides& overrides, std::string_view action, std::string_view default_shortcut);

    /// Records `shortcut` for `action`; a shortcut equal to the default removes the change.
    void SetShortcut(ShortcutOverrides& overrides, const std::string& action, const std::string& shortcut, std::string_view default_shortcut);

    struct CommandShortcut {
        std::string action;
        std::string shortcut;
    };

    /// Commands sharing one key combination, in the order given. Each inner
    /// list has two or more actions.
    [[nodiscard]] std::vector<std::vector<std::string>> FindConflicts(const std::vector<CommandShortcut>& commands);

    /// Reads the [shortcuts] section; entries that are not strings are skipped.
    [[nodiscard]] ShortcutOverrides ReadOverrides(const toml::table& root);

    /// Replaces the [shortcuts] section; removes it when there are no changes.
    void WriteOverrides(toml::table& root, const ShortcutOverrides& overrides);

} // namespace rme::ui::shortcuts
