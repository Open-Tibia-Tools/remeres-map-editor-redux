// SPDX-License-Identifier: MIT
#pragma once

#include <functional>
#include <optional>

#include "app/preferences/preferences_model.h"

class wxWindow;

namespace rme::ui::dialogs {

    /// Reads/writes PreferenceDraft from g_settings and applies the runtime side effects of a saved draft.
    class PreferencesApplyService {
    public:
        explicit PreferencesApplyService(wxWindow* popupParent) noexcept;

        [[nodiscard]] rme::app::preferences::PreferenceDraft LoadDraft() const;

        /// Persists `draft` to config.toml (rolling g_settings back on failure) and applies the effects that differ from
        /// `baseline`. `refreshThemedUi` runs right after a theme switch. Returns the saved draft, or nullopt on failure.
        [[nodiscard]] std::optional<rme::app::preferences::PreferenceDraft> Apply(
            const rme::app::preferences::PreferenceDraft& baseline, rme::app::preferences::PreferenceDraft draft,
            const std::function<void()>& refreshThemedUi
        ) const;

    private:
        void ReapplyVSync() const;

        wxWindow* m_popupParent = nullptr;
    };

} // namespace rme::ui::dialogs
