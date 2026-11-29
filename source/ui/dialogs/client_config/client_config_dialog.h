// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <wx/button.h>
#include <wx/dataview.h>
#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/statbox.h>

#include "app/client_config/client_config_types.h"

namespace rme::ui::controls {
    class FieldHighlightController;
    class StatusBadge;
} // namespace rme::ui::controls

namespace rme::ui::dialogs {

    class ClientDetailPanel;
    class ClientTableStore;

    /// Standalone Qt6-parity Client Configuration dialog operating on isolated ClientConfigDrafts.
    class ClientConfigDialog : public wxDialog {
    public:
        explicit ClientConfigDialog(wxWindow* parent);
        ~ClientConfigDialog() override;

        void RefreshTheme();

    private:
        void BuildUi();
        void LoadDraftsFromRegistry();
        void RebuildTable();
        void SelectDraftIndex(size_t draftIndex);
        [[nodiscard]] rme::app::client_config::ClientConfigDraft* CurrentDraft();

        void OnAddClient();
        void OnDuplicateClient();
        void OnDeleteClient();
        void OnApply();
        void OnSave();
        void OnCloseButton();

        bool CommitDraftsToRegistry(bool saveToDisk);
        [[nodiscard]] bool EnsureDetectionIdleOrWarn();
        void SelectTableRowForDraftId(uint64_t draftId);
        void ResizeTableColumns();

        std::vector<rme::app::client_config::ClientConfigDraft> m_drafts;
        std::vector<size_t> m_visibleIndices;
        uint64_t m_nextDraftId = 1;
        uint64_t m_currentDraftId = 0;
        bool m_ignoreTableSelection = false;
        bool m_lastCommitModifiedActiveAssets = false;

        wxStaticBox* m_clientsBox = nullptr;
        wxButton* m_addBtn = nullptr;
        wxButton* m_dupBtn = nullptr;
        wxButton* m_delBtn = nullptr;
        wxDataViewListCtrl* m_table = nullptr;
        ClientTableStore* m_tableStore = nullptr;

        ClientDetailPanel* m_detailPanel = nullptr;

        std::unique_ptr<rme::ui::controls::FieldHighlightController> m_toolbarHighlight;
        wxPanel* m_footerDivider = nullptr;
        rme::ui::controls::StatusBadge* m_statusBadge = nullptr;
        wxButton* m_applyBtn = nullptr;
        wxButton* m_saveBtn = nullptr;
        wxButton* m_closeBtn = nullptr;
    };

} // namespace rme::ui::dialogs
