// SPDX-License-Identifier: MIT
#pragma once

#include "ui/dialogs/preferences/preferences_tab.h"
#include "ui/dialogs/preferences/preferences_widgets.h"

class wxCheckBox;
class wxChoice;
class wxSpinCtrl;
class wxStaticText;

namespace rme::ui::dialogs {

    /// General tab: startup, map safety, undo/minimap limits and clipboard position format.
    class GeneralPreferencesTab final : public PreferencesTab {
    public:
        explicit GeneralPreferencesTab(wxWindow* parent);

        [[nodiscard]] wxWindow* Page() const noexcept override;
        void Populate(const rme::app::preferences::PreferenceDraft& draft) override;
        void ReadInto(rme::app::preferences::PreferenceDraft& draft) const override;
        void RefreshTheme() override;

    private:
        void UpdatePositionPreview();

        PreferencesPage m_page;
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
    };

} // namespace rme::ui::dialogs
