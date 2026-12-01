// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <wx/dialog.h>

#include "app/preferences/preferences_model.h"

class wxButton;
class wxCheckBox;
class wxChoice;
class wxNotebook;
class wxScrolledWindow;
class wxSlider;
class wxSpinCtrl;
class wxStaticText;

namespace rme::ui::controls {
    class ColorSwatchButton;
    class PathPickerRow;
    class SectionBox;
} // namespace rme::ui::controls

namespace rme::ui::dialogs {

    /// Modern Qt6-parity Preferences dialog with full wxWidgets settings coverage.
    class PreferencesDialog : public wxDialog {
    public:
        explicit PreferencesDialog(wxWindow* parent);
        ~PreferencesDialog() override;

        void RefreshTheme();

    private:
        struct RgbaRowControls {
            rme::ui::controls::ColorSwatchButton* swatch = nullptr;
            wxSpinCtrl* opacitySpin = nullptr;
            wxChoice* blendChoice = nullptr;
            wxStaticText* opacityLabel = nullptr;
            wxStaticText* pctLabel = nullptr;
            wxStaticText* modeLabel = nullptr;
            uint8_t loadedAlpha = 255;
            int loadedPercent = 100;
        };

        void BuildUi();
        void RebuildTabIcons();
        wxWindow* CreateGeneralTab(wxWindow* parent);
        wxWindow* CreateEditorTab(wxWindow* parent);
        wxWindow* CreateGraphicsTab(wxWindow* parent);
        wxWindow* CreateInterfaceTab(wxWindow* parent);
        wxWindow* CreateCompatibilityTab(wxWindow* parent);

        RgbaRowControls
        CreateRgbaRow(rme::ui::controls::SectionBox* section, const wxString& label, const wxString& tooltip = wxEmptyString);
        void ApplyRgbaToRow(RgbaRowControls& row, const rme::app::preferences::RgbaBlendDefault& val);
        rme::app::preferences::RgbaBlendDefault ReadRgbaFromRow(const RgbaRowControls& row) const;

        void LoadFromSettings();
        void PopulateFromDraft(const rme::app::preferences::PreferenceDraft& draft);
        rme::app::preferences::PreferenceDraft ReadDraftFromUi() const;
        bool SaveSettings();
        void OnRestoreDefaults();

        void UpdatePositionPreview();
        void UpdateHigherFloorShadeLabel();
        void UpdateSpeedLabels();
        void UpdatePaletteTooltipControls();

        wxNotebook* m_tabs = nullptr;
        std::vector<wxScrolledWindow*> m_scrollPages;
        std::vector<std::unique_ptr<rme::ui::controls::SectionBox>> m_sections;

        // Footer
        wxButton* m_defaultsBtn = nullptr;
        wxButton* m_cancelBtn = nullptr;
        wxButton* m_applyBtn = nullptr;
        wxButton* m_saveBtn = nullptr;

        // Tab 1: General
        wxCheckBox* m_welcomeDialogChk = nullptr;
        wxCheckBox* m_useUpdaterChk = nullptr;
        wxCheckBox* m_onlyOneInstanceChk = nullptr;
        wxCheckBox* m_alwaysMakeBackupChk = nullptr;
        wxCheckBox* m_showLoadWarningsChk = nullptr;
        wxCheckBox* m_showMissingItemsWarnChk = nullptr;
        wxSpinCtrl* m_undoSizeSpin = nullptr;
        wxSpinCtrl* m_undoMemSizeSpin = nullptr;
        wxSpinCtrl* m_minimapDelaySpin = nullptr;
        wxChoice* m_copyPosFormatChoice = nullptr;
        wxStaticText* m_copyPosPreviewLbl = nullptr;

        // Tab 2: Editor
        wxCheckBox* m_autoAssignDoorIdChk = nullptr;
        wxCheckBox* m_eraserLeaveUniqueChk = nullptr;
        wxCheckBox* m_doodadEraseLikeChk = nullptr;
        wxCheckBox* m_houseRemoveItemsChk = nullptr;
        wxCheckBox* m_autoCreateSpawnChk = nullptr;
        wxCheckBox* m_warnDuplicateIdChk = nullptr;
        wxCheckBox* m_rawLikeSimoneChk = nullptr;
        wxCheckBox* m_groupActionsChk = nullptr;
        wxCheckBox* m_mergeMoveChk = nullptr;
        wxCheckBox* m_mergePasteChk = nullptr;
        wxCheckBox* m_borderizeDragChk = nullptr;
        wxCheckBox* m_borderizePasteChk = nullptr;
        wxSpinCtrl* m_borderizeDragThreshSpin = nullptr;

        // Tab 3: Graphics
        wxChoice* m_floorVisModeChoice = nullptr;
        wxSlider* m_higherFloorShadeSlider = nullptr;
        wxStaticText* m_higherFloorShadeLbl = nullptr;
        wxChoice* m_vsyncChoice = nullptr;
        wxCheckBox* m_antiAliasingChk = nullptr;
        wxCheckBox* m_hideItemsZoomedChk = nullptr;
        wxCheckBox* m_showFpsChk = nullptr;
        wxChoice* m_hardwareProfileChoice = nullptr;
        wxStaticText* m_hardwareSpecsLbl = nullptr;
        wxCheckBox* m_cursorOutlineChk = nullptr;
        wxChoice* m_iconBgChoice = nullptr;

        wxCheckBox* m_zoneBordersEnabledChk = nullptr;
        std::array<RgbaRowControls, 9> m_overlayRows;
        wxButton* m_resetOverlaysBtn = nullptr;

        rme::ui::controls::PathPickerRow* m_screenshotDirRow = nullptr;
        wxChoice* m_screenshotFormatChoice = nullptr;

        // Tab 4: Interface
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
        wxCheckBox* m_paletteTooltipsChk = nullptr;
        wxSlider* m_paletteTooltipDelaySlider = nullptr;
        wxStaticText* m_paletteTooltipDelayLbl = nullptr;
        wxChoice* m_paletteTooltipTileSizeChoice = nullptr;
        wxChoice* m_mapTooltipTileSizeChoice = nullptr;
        wxChoice* m_uiSpriteFilteringChoice = nullptr;
        mutable std::string m_initialPaletteStyle = "32x32 px";
        mutable int m_initialPaletteSelection = 0;
        rme::app::preferences::PreferenceDraft m_persistedBaseline;

        // Tab 5: Compatibility
        wxChoice* m_waypointStorageChoice = nullptr;
        wxStaticText* m_compatNoticeLbl = nullptr;
        wxCheckBox* m_saveOtbMagicChk = nullptr;
    };

} // namespace rme::ui::dialogs
