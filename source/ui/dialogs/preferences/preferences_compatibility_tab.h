// SPDX-License-Identifier: MIT
#pragma once

#include "ui/dialogs/preferences/preferences_tab.h"
#include "ui/dialogs/preferences/preferences_widgets.h"

class wxCheckBox;
class wxChoice;
class wxStaticText;

namespace rme::ui::dialogs {

    /// Compatibility tab: waypoint storage format and OTBM header serialization.
    class CompatibilityPreferencesTab final : public PreferencesTab {
    public:
        explicit CompatibilityPreferencesTab(wxWindow* parent);

        [[nodiscard]] wxWindow* Page() const noexcept override;
        void Populate(const rme::app::preferences::PreferenceDraft& draft) override;
        void ReadInto(rme::app::preferences::PreferenceDraft& draft) const override;
        void RefreshTheme() override;

    private:
        PreferencesPage m_page;
        wxChoice* m_waypointStorageChoice = nullptr;
        wxStaticText* m_compatNoticeLbl = nullptr;
        wxCheckBox* m_saveOtbMagicChk = nullptr;
    };

} // namespace rme::ui::dialogs
