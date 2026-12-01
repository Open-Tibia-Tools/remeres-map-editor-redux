// SPDX-License-Identifier: MIT
#pragma once

#include <vector>

#include "ui/dialogs/preferences/preferences_overlay_row.h"
#include "ui/dialogs/preferences/preferences_tab.h"
#include "ui/dialogs/preferences/preferences_widgets.h"

class wxButton;
class wxCheckBox;
class wxChoice;
class wxSlider;
class wxStaticText;

namespace rme::ui::controls {
    class PathPickerRow;
} // namespace rme::ui::controls

namespace rme::ui::dialogs {

    /// Graphics tab: viewport rendering, hardware profile, brush preview, zone/house overlay colors and screenshots.
    class GraphicsPreferencesTab final : public PreferencesTab {
    public:
        explicit GraphicsPreferencesTab(wxWindow* parent);

        [[nodiscard]] wxWindow* Page() const noexcept override;
        void Populate(const rme::app::preferences::PreferenceDraft& draft) override;
        void ReadInto(rme::app::preferences::PreferenceDraft& draft) const override;
        void RefreshTheme() override;
        void OnSaved(const rme::app::preferences::PreferenceDraft& saved) override;

    private:
        void BuildRenderingSection();
        void BuildHardwareSection();
        void BuildPreviewSection();
        void BuildOverlaySection();
        void BuildScreenshotSection();
        void ResetOverlaysToDefaults();
        void UpdateHigherFloorShadeLabel();

        PreferencesPage m_page;

        wxChoice* m_floorVisModeChoice = nullptr;
        wxSlider* m_higherFloorShadeSlider = nullptr;
        wxStaticText* m_higherFloorShadeLbl = nullptr;
        wxChoice* m_vsyncChoice = nullptr;
        wxCheckBox* m_antiAliasingChk = nullptr;
        wxCheckBox* m_hideItemsZoomedChk = nullptr;
        wxCheckBox* m_showFpsChk = nullptr;

        wxChoice* m_hardwareProfileChoice = nullptr;
        wxStaticText* m_hardwareSpecsLbl = nullptr;

        wxChoice* m_iconBgChoice = nullptr;
        wxCheckBox* m_cursorOutlineChk = nullptr;

        wxCheckBox* m_zoneBordersEnabledChk = nullptr;
        // Each row with the draft field it edits, so populate, read, save and reset need no
        // parallel index into the row specs.
        struct BoundOverlayRow {
            OverlayColorRow row;
            rme::app::preferences::RgbaBlendDefault rme::app::preferences::OverlayDefaultsTable::* member;
        };
        std::vector<BoundOverlayRow> m_overlayRows;
        wxButton* m_resetOverlaysBtn = nullptr;

        rme::ui::controls::PathPickerRow* m_screenshotDirRow = nullptr;
        wxChoice* m_screenshotFormatChoice = nullptr;
    };

} // namespace rme::ui::dialogs
