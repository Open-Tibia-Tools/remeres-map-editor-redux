// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <vector>

#include <wx/dialog.h>

#include "app/preferences/preferences_model.h"
#include "ui/dialogs/preferences/preferences_apply_service.h"

class wxBoxSizer;
class wxButton;
class wxNotebook;

namespace rme::ui::dialogs {

    class PreferencesTab;

    /// Modern Qt6-parity Preferences dialog with full wxWidgets settings coverage.
    class PreferencesDialog : public wxDialog {
    public:
        explicit PreferencesDialog(wxWindow* parent);
        ~PreferencesDialog() override;

        void RefreshTheme();

    private:
        void BuildUi();
        void BuildFooter(wxBoxSizer* root);
        void RebuildTabIcons();

        void PopulateTabs(const rme::app::preferences::PreferenceDraft& draft);
        [[nodiscard]] rme::app::preferences::PreferenceDraft ReadDraftFromTabs() const;
        bool SaveSettings();
        void OnRestoreDefaults();
        void Dismiss(int returnCode);

        PreferencesApplyService m_applyService;
        rme::app::preferences::PreferenceDraft m_persistedBaseline;

        wxNotebook* m_tabs = nullptr;
        std::vector<std::unique_ptr<PreferencesTab>> m_pages;

        wxButton* m_defaultsBtn = nullptr;
        wxButton* m_cancelBtn = nullptr;
        wxButton* m_applyBtn = nullptr;
        wxButton* m_saveBtn = nullptr;
    };

} // namespace rme::ui::dialogs
