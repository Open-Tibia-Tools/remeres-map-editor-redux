// SPDX-License-Identifier: MIT
#pragma once

#include "ui/dialogs/preferences/preferences_tab.h"
#include "ui/dialogs/preferences/preferences_widgets.h"

class wxCheckBox;
class wxSpinCtrl;

namespace rme::ui::dialogs {

    /// Editor tab: brush placement behaviour, placement safety and selection/borderize/history options.
    class EditorPreferencesTab final : public PreferencesTab {
    public:
        explicit EditorPreferencesTab(wxWindow* parent);

        [[nodiscard]] wxWindow* Page() const noexcept override;
        void Populate(const rme::app::preferences::PreferenceDraft& draft) override;
        void ReadInto(rme::app::preferences::PreferenceDraft& draft) const override;
        void RefreshTheme() override;

    private:
        PreferencesPage m_page;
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
    };

} // namespace rme::ui::dialogs
