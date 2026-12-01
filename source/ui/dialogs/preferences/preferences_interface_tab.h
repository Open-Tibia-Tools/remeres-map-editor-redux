// SPDX-License-Identifier: MIT
#pragma once

#include <string>

#include "ui/dialogs/preferences/preferences_tab.h"
#include "ui/dialogs/preferences/preferences_widgets.h"

class wxCheckBox;
class wxChoice;
class wxSlider;
class wxStaticText;

namespace rme::ui::dialogs {

    /// Interface tab: mouse navigation, scroll/zoom speed, palette icon style, theme and container icon size.
    class InterfacePreferencesTab final : public PreferencesTab {
    public:
        explicit InterfacePreferencesTab(wxWindow* parent);

        [[nodiscard]] wxWindow* Page() const noexcept override;
        void Populate(const rme::app::preferences::PreferenceDraft& draft) override;
        void ReadInto(rme::app::preferences::PreferenceDraft& draft) const override;
        void RefreshTheme() override;
        void OnSaved(const rme::app::preferences::PreferenceDraft& saved) override;

    private:
        void BuildMouseSection();
        void BuildAppearanceSection();
        void UpdateSpeedLabels();

        PreferencesPage m_page;
        wxCheckBox* m_switchMouseButtonsChk = nullptr;
        wxCheckBox* m_doubleClickPropsChk = nullptr;
        wxCheckBox* m_invertScrollChk = nullptr;
        wxSlider* m_scrollSpeedSlider = nullptr;
        wxStaticText* m_scrollSpeedLbl = nullptr;
        wxSlider* m_zoomSpeedSlider = nullptr;
        wxStaticText* m_zoomSpeedLbl = nullptr;
        wxChoice* m_paletteStyleChoice = nullptr;
        wxChoice* m_themeChoice = nullptr;
        wxCheckBox* m_largeContainerIconsChk = nullptr;
        /// Persisted style string, kept verbatim (legacy aliases included) while its entry stays selected.
        std::string m_loadedPaletteStyle = "32x32 px";
    };

} // namespace rme::ui::dialogs
