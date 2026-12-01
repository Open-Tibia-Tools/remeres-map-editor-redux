// SPDX-License-Identifier: MIT
#pragma once

class wxWindow;

namespace rme::app::preferences {
    struct PreferenceDraft;
} // namespace rme::app::preferences

namespace rme::ui::dialogs {

    /// One Preferences notebook page: owns its controls and maps them to and from a PreferenceDraft.
    class PreferencesTab {
    public:
        PreferencesTab() = default;
        virtual ~PreferencesTab() = default;

        PreferencesTab(const PreferencesTab&) = delete;
        PreferencesTab& operator=(const PreferencesTab&) = delete;

        [[nodiscard]] virtual wxWindow* Page() const noexcept = 0;
        virtual void Populate(const rme::app::preferences::PreferenceDraft& draft) = 0;
        virtual void ReadInto(rme::app::preferences::PreferenceDraft& draft) const = 0;
        virtual void RefreshTheme() = 0;
        /// Called after the draft was persisted, so the tab can rebase state it compares against.
        virtual void OnSaved(const rme::app::preferences::PreferenceDraft& /*saved*/) { }
    };

} // namespace rme::ui::dialogs
