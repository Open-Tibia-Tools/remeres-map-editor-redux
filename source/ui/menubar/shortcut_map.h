// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <toml++/toml.h>

// Keyboard shortcuts of the menu commands that the user changed (File >
// Keyboard Shortcuts...). The defaults stay in data/menubar.xml; only the
// changes are kept, in the [shortcuts] section of config.toml, keyed by the
// menu action name. Free of wxWidgets, so it can be unit-tested.
// See docs/ui/keyboard-shortcuts.md.
namespace rme::ui::shortcuts {

    inline constexpr std::string_view kConfigSection = "shortcuts";

    /// Action name -> shortcut as wxWidgets reads it ("Ctrl+Shift+K", "F9").
    /// An empty shortcut means the user removed the default one.
    using ShortcutOverrides = std::map<std::string, std::string>;

    /// What one save changes, per action: a shortcut to store, or std::nullopt
    /// to drop the user's change so the default applies again.
    using ShortcutChanges = std::map<std::string, std::optional<std::string>>;

    /// The same key combination written one way: modifiers in the order
    /// Ctrl, Alt, Shift, key names upper case without spaces, common aliases
    /// folded ("Del" and "Delete", "Num +" and "KP_Add"). Empty for an empty
    /// or modifier-only text.
    [[nodiscard]] std::string CanonicalShortcut(std::string_view shortcut);

    /// The shortcut a command uses: the user's change if there is one, else the default.
    [[nodiscard]] std::string EffectiveShortcut(const ShortcutOverrides& overrides, std::string_view action, std::string_view default_shortcut);

    /// Records `shortcut` for `action`; a shortcut equal to the default removes the change.
    void SetShortcut(ShortcutOverrides& overrides, const std::string& action, const std::string& shortcut, std::string_view default_shortcut);

    /// Drops the user's changes of `actions` so their defaults apply again;
    /// changes of other actions (not in this menu) stay.
    void ResetToDefaults(ShortcutOverrides& overrides, const std::vector<std::string>& actions);

    struct CommandShortcut {
        std::string action;
        std::string shortcut;
    };

    /// Commands sharing one key combination, in the order given. Each inner
    /// list has two or more actions.
    [[nodiscard]] std::vector<std::vector<std::string>> FindConflicts(const std::vector<CommandShortcut>& commands);

    /// What the map canvas does itself with this key combination (arrows,
    /// Tab, number keys...), or std::nullopt when the canvas ignores it. A
    /// menu shortcut on such a key takes it away from the map.
    [[nodiscard]] std::optional<std::string_view> MapKeyUse(std::string_view shortcut);

    struct MapKeyClash {
        std::string action;
        std::string shortcut;
        std::string map_use;
    };

    /// The shortcuts in `changes` that land on a key the map canvas uses.
    [[nodiscard]] std::vector<MapKeyClash> FindMapKeyClashes(const ShortcutChanges& changes);

    struct ListedCommand {
        std::string action;
        std::string menu_path;
        std::string shortcut;
    };

    /// Indexes of the commands whose menu path or shortcut contains `needle`
    /// (case-insensitive). `keep_action` stays listed even when it no longer
    /// matches: the command whose shortcut is being edited.
    [[nodiscard]] std::vector<size_t> VisibleCommands(const std::vector<ListedCommand>& commands, std::string_view needle, std::optional<std::string_view> keep_action);

    struct ReadResult {
        ShortcutOverrides overrides;
        /// Entries that were ignored, one line each, for the load warnings.
        std::vector<std::string> warnings;
    };

    /// Reads the [shortcuts] section. A section that is not a table and
    /// values that are not text are ignored and reported in `warnings`.
    [[nodiscard]] ReadResult ReadOverrides(const toml::table& root);

    /// Removes the shortcuts `is_valid` rejects and returns one warning per removed entry.
    [[nodiscard]] std::vector<std::string> DropInvalidShortcuts(ShortcutOverrides& overrides, const std::function<bool(const std::string&)>& is_valid);

    /// The actions whose shortcut differs between `before` and `after`.
    [[nodiscard]] ShortcutChanges DiffOverrides(const ShortcutOverrides& before, const ShortcutOverrides& after);

    /// Writes `changes` into the [shortcuts] section and leaves every other
    /// entry as it is, including ones ReadOverrides ignored. Removes the
    /// section when it ends up empty.
    void ApplyChanges(toml::table& root, const ShortcutChanges& changes);

    /// Replaces the [shortcuts] section of `root` with the one in `saved` (the
    /// config.toml on disk), so saving keeps the shortcuts another editor
    /// instance saved meanwhile.
    void CopySavedSection(toml::table& root, const toml::table& saved);

} // namespace rme::ui::shortcuts
