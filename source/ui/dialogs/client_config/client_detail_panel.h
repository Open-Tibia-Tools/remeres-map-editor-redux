// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <vector>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include "app/client_config/client_config_types.h"
#include "ui/controls/status_badge.h"

namespace rme::ui::controls {
    class FieldHighlightController;
    class PathPickerRow;
    class SectionBox;
    class SegmentedControl;
} // namespace rme::ui::controls

namespace rme::ui::dialogs {

    /// Scrollable detail editor for a ClientConfigDraft with guided new-client flow and async detection.
    class ClientDetailPanel : public wxScrolledWindow {
    public:
        using DraftMutatedCallback = std::function<void()>;
        using StatusCallback = std::function<void(const wxString&, rme::ui::controls::StatusSeverity)>;
        using DefaultToggledCallback = std::function<void(uint64_t draftId, bool isDefault)>;

        explicit ClientDetailPanel(wxWindow* parent);
        ~ClientDetailPanel() override;

        void SetTemplatesProvider(std::function<std::vector<rme::app::client_config::ClientConfigDraft>()> provider);
        void SetOnDraftMutated(DraftMutatedCallback cb);
        void SetOnStatusMessage(StatusCallback cb);
        void SetOnDefaultToggled(DefaultToggledCallback cb);

        void LoadFromDraft(rme::app::client_config::ClientConfigDraft* draft);
        void PrepareForNewClient(rme::app::client_config::ClientConfigDraft* draft);
        void CommitUiToDraft();
        void DetachDraft();
        void ClearForm();
        void MarkSaved();
        void SyncDefaultFromTable(bool isDefault);
        [[nodiscard]] bool HasPendingDetection() const noexcept
        {
            return m_pendingDetection;
        }

        void RefreshTheme();

    private:
        using VersionComboEntry = rme::app::client_config::VersionComboEntry;

        void BuildUi();
        void PopulateVersionCombo(rme::app::client_config::DataSourceKind source, bool includePlaceholder);
        void ApplyVersionEntries(std::vector<VersionComboEntry> entries);
        void ClearAutoItemsDbProvenance();
        void ApplyTemplateToDraft(const rme::app::client_config::ClientConfigDraft& tpl);
        void UpdateDataSourceControls(rme::app::client_config::DataSourceKind source);
        void UpdateParserBadge(uint32_t version, bool isProtobuf);
        void SetExtendedSectionsVisible(bool visible);
        void SyncHighlightsFromDraft();
        void MarkFieldEdited(wxWindow* widget, std::string_view key);
        void OnDataDirectoryCommitted();
        void RunAsyncDetection();
        void InvalidatePendingDetection();
        [[nodiscard]] int FindVersionSelectionForDraft(const rme::app::client_config::ClientConfigDraft& draft) const;

        void OnDataSourceChanged();
        void OnVersionChoiceChanged();

        rme::app::client_config::ClientConfigDraft* m_currentDraft = nullptr;
        bool m_updatingForm = false;
        bool m_pendingDetection = false;
        bool m_autoItemsDbFromClientPath = false;
        int m_lastNonCustomVersionSelection = wxNOT_FOUND;
        uint64_t m_nextDetectionRequestId = 0;
        uint64_t m_activeDetectionRequestId = 0;

        std::function<std::vector<rme::app::client_config::ClientConfigDraft>()> m_templatesProvider;
        DraftMutatedCallback m_onDraftMutated;
        StatusCallback m_onStatus;
        DefaultToggledCallback m_onDefaultToggled;

        std::unique_ptr<rme::ui::controls::FieldHighlightController> m_highlight;
        std::vector<VersionComboEntry> m_versionEntries;
        // Shared ownership required: detached detection worker thread and CallAfter lambda can outlive panel destruction.
        std::shared_ptr<std::atomic<bool>> m_aliveFlag = std::make_shared<std::atomic<bool>>(true);

        // Section 1: Identity
        std::unique_ptr<rme::ui::controls::SectionBox> m_identitySec;
        rme::ui::controls::SegmentedControl* m_sourceSeg = nullptr;
        wxPanel* m_versionHighlightFrame = nullptr;
        wxChoice* m_versionChoice = nullptr;
        wxStaticText* m_parserLabel = nullptr;
        wxTextCtrl* m_nameEdit = nullptr;
        wxTextCtrl* m_descEdit = nullptr;

        // Section 2: Files & Paths
        std::unique_ptr<rme::ui::controls::SectionBox> m_filesSec;
        rme::ui::controls::PathPickerRow* m_clientPathRow = nullptr;
        rme::ui::controls::PathPickerRow* m_dataDirRow = nullptr;
        rme::ui::controls::PathPickerRow* m_metadataFileRow = nullptr;
        rme::ui::controls::PathPickerRow* m_spritesFileRow = nullptr;
        rme::ui::controls::PathPickerRow* m_itemsDbRow = nullptr;

        // Section 3 & 4: Compatibility + Signatures
        wxBoxSizer* m_pairRowSizer = nullptr;
        std::unique_ptr<rme::ui::controls::SectionBox> m_compatSec;
        wxTextCtrl* m_otbIdEdit = nullptr;
        wxTextCtrl* m_otbMajorEdit = nullptr;
        wxTextCtrl* m_otbmEdit = nullptr;

        std::unique_ptr<rme::ui::controls::SectionBox> m_sigsSec;
        wxTextCtrl* m_datSigEdit = nullptr;
        wxTextCtrl* m_sprSigEdit = nullptr;

        // Section 5: Features
        std::unique_ptr<rme::ui::controls::SectionBox> m_featsSec;
        wxCheckBox* m_transparencyChk = nullptr;
        wxCheckBox* m_extendedChk = nullptr;
        wxCheckBox* m_frameDurationsChk = nullptr;
        wxCheckBox* m_frameGroupsChk = nullptr;

        // Section 6: Default Client
        std::unique_ptr<rme::ui::controls::SectionBox> m_defaultSec;
        wxCheckBox* m_setDefaultChk = nullptr;
    };

} // namespace rme::ui::dialogs
