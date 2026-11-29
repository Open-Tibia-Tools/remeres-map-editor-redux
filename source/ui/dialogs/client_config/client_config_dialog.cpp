// SPDX-License-Identifier: MIT
#include "ui/dialogs/client_config/client_config_dialog.h"

#include <algorithm>
#include <format>
#include <optional>
#include <unordered_map>
#include <unordered_set>

#include <wx/dc.h>
#include <wx/renderer.h>
#include <wx/sizer.h>

#include "app/client_config/client_asset_resolver.h"
#include "app/client_config/saved_clients_store.h"
#include "app/client_version.h"
#include "app/definitions.h"
#include "app/managers/version_manager.h"
#include "app/settings.h"
#include "ui/controls/field_highlight_controller.h"
#include "ui/controls/status_badge.h"
#include "ui/controls/themed_button.h"
#include "ui/dialog_util.h"
#include "ui/dialogs/client_config/client_detail_panel.h"
#include "ui/theme.h"
#include "util/common.h"
#include "util/file_system.h"
#include "util/image_manager.h"

namespace rme::ui::dialogs {

    class ClientTableStore final : public wxDataViewListStore {
    public:
        void SetActiveDraftIndex(std::optional<size_t> draftIndex) noexcept
        {
            m_activeDraftIndex = draftIndex;
        }

        bool GetAttrByRow(unsigned int row, unsigned int WXUNUSED(col), wxDataViewItemAttr& attr) const override
        {
            if (!m_activeDraftIndex.has_value() || row >= GetCount()) {
                return false;
            }
            const wxDataViewItem item = GetItem(row);
            if (!item.IsOk() || static_cast<size_t>(GetItemData(item)) != *m_activeDraftIndex) {
                return false;
            }
            attr.SetBackgroundColour(Theme::Get(Theme::Role::Accent));
            attr.SetColour(Theme::Get(Theme::Role::TextOnAccent));
            attr.SetBold(true);
            return true;
        }

    private:
        std::optional<size_t> m_activeDraftIndex;
    };

    namespace {

        void FillActiveRowCellBackground(const wxDataViewCtrl* view, const wxRect& cell, wxDC* dc, int state)
        {
            if (!dc || (state & wxDATAVIEW_CELL_SELECTED) == 0) {
                return;
            }
            const int pad = view ? view->FromDIP(4) : 4;
            const wxRect expandedRowRect(cell.x - pad, cell.y, cell.width + 2 * pad, cell.height);
            dc->DestroyClippingRegion();
            wxDCClipper clip(*dc, expandedRowRect);
            dc->SetPen(*wxTRANSPARENT_PEN);
            dc->SetBrush(wxBrush(Theme::Get(Theme::Role::Accent)));
            dc->DrawRectangle(expandedRowRect);
        }

        class ClientTextCellRenderer final : public wxDataViewCustomRenderer {
        public:
            explicit ClientTextCellRenderer(int align = wxDVR_DEFAULT_ALIGNMENT) :
                wxDataViewCustomRenderer(GetDefaultType(), wxDATAVIEW_CELL_INERT, align)
            {
            }

            bool SetValue(const wxVariant& value) override
            {
                m_value = value.GetString();
                return true;
            }

            bool GetValue(wxVariant& value) const override
            {
                value = m_value;
                return true;
            }

            wxSize GetSize() const override
            {
                return wxSize(-1, -1);
            }

            bool Render(wxRect cell, wxDC* dc, int state) override
            {
                if (!dc) {
                    return false;
                }
                FillActiveRowCellBackground(GetView(), cell, dc, state);
                if ((state & wxDATAVIEW_CELL_SELECTED) != 0) {
                    const wxDCTextColourChanger fg(*dc, Theme::Get(Theme::Role::TextOnAccent));
                    RenderText(m_value, 0, cell, dc, state & ~wxDATAVIEW_CELL_SELECTED);
                } else {
                    RenderText(m_value, 0, cell, dc, state);
                }
                return true;
            }

        private:
            wxString m_value;
        };

        class ClientToggleCellRenderer final : public wxDataViewCustomRenderer {
        public:
            ClientToggleCellRenderer() : wxDataViewCustomRenderer(wxS("bool"), wxDATAVIEW_CELL_ACTIVATABLE, wxALIGN_CENTER) { }

            bool SetValue(const wxVariant& value) override
            {
                m_toggle = value.GetBool();
                return true;
            }

            bool GetValue(wxVariant& value) const override
            {
                value = m_toggle;
                return true;
            }

            wxSize GetSize() const override
            {
                return wxSize(-1, -1);
            }

            bool Render(wxRect cell, wxDC* dc, int state) override
            {
                if (!dc) {
                    return false;
                }
                FillActiveRowCellBackground(GetView(), cell, dc, state);

                wxWindow* win = GetView();
                const wxSize cbSize = wxRendererNative::Get().GetCheckBoxSize(win);
                const wxRect boxRect(
                    cell.x + std::max(0, (cell.width - cbSize.GetWidth()) / 2),
                    cell.y + std::max(0, (cell.height - cbSize.GetHeight()) / 2), cbSize.GetWidth(), cbSize.GetHeight()
                );
                int flags = m_toggle ? wxCONTROL_CHECKED : 0;
                if (GetMode() == wxDATAVIEW_CELL_INERT) {
                    flags |= wxCONTROL_DISABLED;
                }
                wxRendererNative::Get().DrawCheckBox(win, *dc, boxRect, flags);
                return true;
            }

            bool ActivateCell(
                const wxRect& cell, wxDataViewModel* model, const wxDataViewItem& item, unsigned int col, const wxMouseEvent* mouseEvent
            ) override
            {
                if (!model || !item.IsOk()) {
                    return false;
                }
                if (mouseEvent) {
                    const wxSize cbSize = wxRendererNative::Get().GetCheckBoxSize(GetView());
                    const wxPoint pos = mouseEvent->GetPosition();
                    const bool cellLocal = (pos.x >= 0 && pos.x < cell.width && pos.y >= 0 && pos.y < cell.height);
                    const wxPoint localPos = cellLocal ? pos : (pos - cell.GetTopLeft());
                    const wxRect localBox(
                        std::max(0, (cell.width - cbSize.GetWidth()) / 2), std::max(0, (cell.height - cbSize.GetHeight()) / 2),
                        cbSize.GetWidth(), cbSize.GetHeight()
                    );
                    if (!localBox.Contains(localPos)) {
                        return false;
                    }
                }
                wxVariant cur;
                model->GetValue(cur, item, col);
                return model->ChangeValue(wxVariant(!cur.GetBool()), item, col);
            }

        private:
            bool m_toggle = false;
        };

    } // namespace

    namespace {

        using namespace rme::app::client_config;
        using namespace rme::ui::controls;

        ClientConfigDraft DraftFromClientVersion(const ClientVersion& cv, uint64_t draftId, const ClientVersion* latest)
        {
            ClientConfigDraft d;
            d.draftId = draftId;
            d.originalName = cv.getName();
            d.existedInRegistry = true;
            d.definitionMode = cv.getItemDefinitionMode();
            d.version = cv.getVersion();
            d.name = cv.getName();
            d.baseTemplate = cv.getBaseTemplate();
            d.description = cv.getDescription();
            d.clientPath = nstr(cv.getClientPath().GetFullPath());
            d.dataDirectory = cv.getDataDirectory();
            d.dataDirUserOverwritten = std::filesystem::path(d.dataDirectory).is_absolute();
            d.metadataFile = cv.getMetadataFile();
            d.spritesFile = cv.getSpritesFile();
            d.itemsDbPath = cv.getItemsDbFile();
            d.itemsDbUserOverwritten = !d.itemsDbPath.empty();
            d.otbId = cv.getOtbId();
            d.otbMajor = cv.getOtbMajor();
            for (const auto mv : cv.getMapVersionsSupported()) {
                d.otbmVersions.push_back(static_cast<int>(mv) + 1);
            }
            d.datSignature = cv.getDatSignature();
            d.sprSignature = cv.getSprSignature();
            d.transparency = cv.isTransparent();
            d.extended = cv.isExtended();
            d.frameDurations = cv.hasFrameDurations();
            d.frameGroups = cv.hasFrameGroups();
            d.isDefault = (&cv == latest);
            return d;
        }

        void ApplyDraftToClientVersion(const ClientConfigDraft& d, ClientVersion& cv)
        {
            cv.setVisible(true);
            cv.setVersion(d.version);
            cv.setName(d.name);
            cv.setBaseTemplate(d.baseTemplate);
            cv.setDescription(d.description);
            cv.setConfigType(toString(d.definitionMode));
            cv.setClientPath(d.clientPath.empty() ? FileName() : FileName::DirName(wxstr(d.clientPath)));
            cv.setDataDirectory(d.dataDirectory);
            cv.setMetadataFile(d.metadataFile);
            cv.setSpritesFile(d.spritesFile);
            const bool noOtb = (d.definitionMode == ItemDefinitionMode::DatOnly || d.definitionMode == ItemDefinitionMode::ProtobufOnly);
            cv.setItemsDbFile(noOtb ? std::string() : d.itemsDbPath);
            cv.setOtbId(d.otbId);
            cv.setOtbMajor(d.otbMajor);

            std::vector<MapVersionID> mapVers;
            for (int v : d.otbmVersions) {
                if (v >= 1 && v <= 5) {
                    mapVers.push_back(static_cast<MapVersionID>(v - 1));
                }
            }
            if (mapVers.empty()) {
                mapVers.push_back(MAP_OTBM_4);
            }
            cv.setMapVersionsSupported(mapVers);

            cv.setDatSignature(d.datSignature);
            cv.setSprSignature(d.sprSignature);
            cv.setDatFormat(ClientVersion::getDatFormatForVersion(static_cast<int>(d.version)));
            cv.setTransparent(d.transparency);
            cv.setExtended(d.extended);
            cv.setFrameDurations(d.frameDurations);
            cv.setFrameGroups(d.frameGroups);
        }

    } // namespace

    ClientConfigDialog::ClientConfigDialog(wxWindow* parent) :
        wxDialog(
            parent, wxID_ANY, "Client Configuration", wxDefaultPosition, parent ? parent->FromDIP(wxSize(1040, 820)) : wxSize(1040, 820),
            wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER
        )
    {
        SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        SetForegroundColour(Theme::Get(Theme::Role::Text));
        SetMinSize(FromDIP(wxSize(900, 620)));

        wxIcon icon;
        icon.CopyFromBitmap(IMAGE_MANAGER.GetBitmap(ICON_SERVER, FromDIP(wxSize(32, 32))));
        SetIcon(icon);

        m_toolbarHighlight = std::make_unique<FieldHighlightController>();
        BuildUi();
        LoadDraftsFromRegistry();
        RebuildTable();
        CentreOnParent();
    }

    ClientConfigDialog::~ClientConfigDialog()
    {
        m_toolbarHighlight.reset();
    }

    void ClientConfigDialog::BuildUi()
    {
        auto* root = new wxBoxSizer(wxVERTICAL);
        auto* mid = new wxBoxSizer(wxHORIZONTAL);

        // Left master column inside native "Clients" StaticBox
        auto* clientsBoxSizer = new wxStaticBoxSizer(wxVERTICAL, this, "Clients");
        m_clientsBox = clientsBoxSizer->GetStaticBox();
        m_clientsBox->SetFont(Theme::GetFont(9, true));
        m_clientsBox->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_clientsBox->SetBackgroundColour(Theme::Get(Theme::Role::Surface));

        auto* leftCol = new wxBoxSizer(wxVERTICAL);
        auto* tools = new wxBoxSizer(wxHORIZONTAL);

        auto makeTool = [this](std::string_view ico, const wxString& tip) {
            auto* b = new wxButton(m_clientsBox, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(32, 28)), wxBU_NOTEXT);
            b->SetMinSize(FromDIP(wxSize(32, 28)));
            b->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ico, Theme::Get(Theme::Role::Text)));
            ApplyThemeButtonStyle(b, Theme::Role::SecondaryButton, Theme::Role::Text);
            b->SetToolTip(tip);
            b->SetCursor(wxCursor(wxCURSOR_HAND));
            return b;
        };

        m_addBtn = new wxButton(m_clientsBox, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(32, 28)), wxBU_NOTEXT);
        m_addBtn->SetMinSize(FromDIP(wxSize(32, 28)));
        m_addBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_PLUS, Theme::Get(Theme::Role::TextOnAccent)));
        ApplyThemeButtonStyle(m_addBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        m_addBtn->SetToolTip("Add a new client version");
        m_addBtn->SetCursor(wxCursor(wxCURSOR_HAND));
        m_dupBtn = makeTool(ICON_COPY, "Duplicate selected client version");
        m_delBtn = makeTool(ICON_TRASH_CAN, "Delete selected client version");
        if (m_toolbarHighlight) {
            m_toolbarHighlight->RegisterDefaultBase(m_addBtn, Theme::Role::PrimaryButton, HighlightStyle::AccentPulse);
            m_toolbarHighlight->SetState(m_addBtn, FieldVisualState::GuidedPulsing);
        }

        tools->Add(m_addBtn, wxSizerFlags().Border(wxRIGHT, FromDIP(6)));
        tools->Add(m_dupBtn, wxSizerFlags().Border(wxRIGHT, FromDIP(6)));
        tools->Add(m_delBtn, 0);
        tools->AddStretchSpacer();
        leftCol->Add(tools, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(6)));

        m_table = new wxDataViewListCtrl(m_clientsBox, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxDV_SINGLE);
        m_table->SetMinSize(wxSize(FromDIP(370), -1));
        m_table->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_table->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_table->SetAlternateRowColour(Theme::Get(Theme::Role::Background));
        const wxObjectDataPtr<ClientTableStore> tableStore(new ClientTableStore());
        m_tableStore = tableStore.get();
        m_table->AssociateModel(tableStore.get());
        auto appendCustomTextCol = [this](const wxString& title, int widthDip, wxAlignment align, int flags) {
            auto* col = new wxDataViewColumn(
                title, new ClientTextCellRenderer(align), m_table->GetColumnCount(), FromDIP(widthDip), align, flags
            );
            m_table->AppendColumn(col);
        };
        appendCustomTextCol("#", 32, wxALIGN_CENTER, wxDATAVIEW_COL_RESIZABLE);
        appendCustomTextCol("Name", 150, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE);
        appendCustomTextCol("Ver", 52, wxALIGN_CENTER, wxDATAVIEW_COL_RESIZABLE);
        appendCustomTextCol("Type", 52, wxALIGN_CENTER, wxDATAVIEW_COL_RESIZABLE);
        m_table->AppendColumn(
            new wxDataViewColumn("Default", new ClientToggleCellRenderer(), m_table->GetColumnCount(), FromDIP(62), wxALIGN_CENTER, 0)
        );
        leftCol->Add(m_table, wxSizerFlags(1).Expand());

        clientsBoxSizer->Add(leftCol, wxSizerFlags(1).Expand().Border(wxALL, FromDIP(8)));
        mid->Add(clientsBoxSizer, wxSizerFlags().Expand().Border(wxRIGHT, FromDIP(10)));

        // Right detail column
        m_detailPanel = new ClientDetailPanel(this);
        m_detailPanel->SetTemplatesProvider([]() {
            std::vector<ClientConfigDraft> templates;
            const auto rawTemplates = ClientVersion::getTemplates();
            templates.reserve(rawTemplates.size());
            for (const auto* cv : rawTemplates) {
                if (cv) {
                    templates.push_back(DraftFromClientVersion(*cv, 0, nullptr));
                }
            }
            return templates;
        });
        m_detailPanel->SetOnDraftMutated([this]() {
            if (auto* d = CurrentDraft()) {
                for (int row = 0; row < m_table->GetItemCount(); ++row) {
                    const wxDataViewItem item = m_table->RowToItem(row);
                    if (item.IsOk() && static_cast<size_t>(m_table->GetItemData(item)) < m_drafts.size()
                        && m_drafts[static_cast<size_t>(m_table->GetItemData(item))].draftId == d->draftId) {
                        const unsigned int uRow = static_cast<unsigned int>(row);
                        m_table->SetValue(wxVariant(wxstr(d->name)), uRow, 1);
                        m_table->SetValue(wxVariant(wxstr(std::to_string(d->version))), uRow, 2);
                        m_table->SetValue(wxVariant(wxstr(GetDataSourceBadge(d->definitionMode))), uRow, 3);
                        break;
                    }
                }
            }
        });
        m_detailPanel->SetOnStatusMessage([this](const wxString& msg, StatusSeverity sev) {
            if (m_statusBadge) {
                m_statusBadge->SetStatus(msg, sev);
            }
        });
        m_detailPanel->SetOnDefaultToggled([this](uint64_t draftId, bool isDefault) {
            if (isDefault) {
                for (auto& d : m_drafts) {
                    if (d.draftId != draftId) {
                        d.isDefault = false;
                    }
                }
            }
            m_ignoreTableSelection = true;
            for (int row = 0; row < m_table->GetItemCount(); ++row) {
                const wxDataViewItem item = m_table->RowToItem(row);
                if (!item.IsOk()) {
                    continue;
                }
                const size_t idx = static_cast<size_t>(m_table->GetItemData(item));
                if (idx < m_drafts.size()) {
                    m_table->SetValue(wxVariant(m_drafts[idx].isDefault), static_cast<unsigned int>(row), 4);
                }
            }
            m_ignoreTableSelection = false;
        });
        mid->Add(m_detailPanel, wxSizerFlags(1).Expand());

        root->Add(mid, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT | wxTOP, FromDIP(10)));

        m_footerDivider = new wxPanel(this, wxID_ANY);
        m_footerDivider->SetMinSize(wxSize(-1, FromDIP(1)));
        m_footerDivider->SetBackgroundColour(Theme::Get(Theme::Role::Border));
        root->Add(m_footerDivider, wxSizerFlags().Expand().Border(wxALL, FromDIP(10)));

        // Footer
        auto* footer = new wxBoxSizer(wxHORIZONTAL);
        m_statusBadge = new StatusBadge(this);
        footer->Add(m_statusBadge, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, FromDIP(10)));

        m_applyBtn = new wxButton(this, wxID_APPLY, "Apply");
        m_applyBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_applyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SYNC, Theme::Get(Theme::Role::Text)));
        m_applyBtn->SetToolTip("Apply changes in memory");
        ApplyThemeButtonStyle(m_applyBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_applyBtn, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

        m_saveBtn = new wxButton(this, wxID_OK, "Save");
        m_saveBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_saveBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_FLOPPY_DISK, Theme::Get(Theme::Role::TextOnAccent)));
        m_saveBtn->SetToolTip("Save configuration to saved_clients.toml");
        m_saveBtn->SetDefault();
        ApplyThemeButtonStyle(m_saveBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        footer->Add(m_saveBtn, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

        m_closeBtn = new wxButton(this, wxID_CANCEL, "Close");
        m_closeBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_closeBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK, Theme::Get(Theme::Role::Text)));
        m_closeBtn->SetToolTip("Close without saving uncommitted changes");
        ApplyThemeButtonStyle(m_closeBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_closeBtn, wxSizerFlags().CenterVertical());

        root->Add(footer, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(10)));
        SetSizer(root);

        if (auto* detailSizer = m_detailPanel ? m_detailPanel->GetSizer() : nullptr) {
            const int detailH = detailSizer->CalcMin().GetHeight();
            const int dividerH = m_footerDivider->GetMinSize().GetHeight();
            const int footerH = footer->CalcMin().GetHeight();
            const int targetClientHeight = detailH + dividerH + footerH + FromDIP(10) * 4;
            SetClientSize(wxSize(FromDIP(1040), targetClientHeight));
        }
        Layout();

        m_table->Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {
            ResizeTableColumns();
            e.Skip();
        });
        m_table->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent&) {
            if (m_ignoreTableSelection) {
                return;
            }
            const wxDataViewItem item = m_table->GetSelection();
            if (!item.IsOk()) {
                return;
            }
            const size_t idx = static_cast<size_t>(m_table->GetItemData(item));
            if (idx < m_drafts.size()) {
                SelectDraftIndex(idx);
            }
        });
        m_table->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, [this](wxDataViewEvent& evt) {
            if (m_ignoreTableSelection || evt.GetColumn() != 4 || !evt.GetItem().IsOk()) {
                return;
            }
            const int row = m_table->ItemToRow(evt.GetItem());
            if (row == wxNOT_FOUND) {
                return;
            }
            const size_t idx = static_cast<size_t>(m_table->GetItemData(evt.GetItem()));
            if (idx >= m_drafts.size()) {
                return;
            }

            wxVariant val;
            m_table->GetValue(val, static_cast<unsigned int>(row), 4);
            const bool isDefault = val.GetBool();
            m_drafts[idx].isDefault = isDefault;
            m_drafts[idx].dirty = true;

            if (isDefault) {
                for (size_t i = 0; i < m_drafts.size(); ++i) {
                    if (i != idx) {
                        m_drafts[i].isDefault = false;
                    }
                }
                m_ignoreTableSelection = true;
                for (int r = 0; r < m_table->GetItemCount(); ++r) {
                    if (r != row) {
                        m_table->SetValue(wxVariant(false), static_cast<unsigned int>(r), 4);
                    }
                }
                m_ignoreTableSelection = false;
            }
            if (auto* cur = CurrentDraft(); cur && m_detailPanel) {
                m_detailPanel->SyncDefaultFromTable(cur->isDefault);
            }
        });
        m_addBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnAddClient(); });
        m_dupBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnDuplicateClient(); });
        m_delBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnDeleteClient(); });
        m_applyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply(); });
        m_saveBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnSave(); });
        m_closeBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnCloseButton(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { OnCloseButton(); });
    }

    void ClientConfigDialog::LoadDraftsFromRegistry()
    {
        m_drafts.clear();
        const ClientVersion* latest = ClientVersion::getLatestVersion();
        for (const auto* cv : ClientVersion::getAll()) {
            if (!cv) {
                continue;
            }
            m_drafts.push_back(DraftFromClientVersion(*cv, m_nextDraftId++, latest));
        }
    }

    void ClientConfigDialog::RebuildTable()
    {
        m_visibleIndices = FilterClientDrafts(m_drafts, {});

        m_ignoreTableSelection = true;
        m_table->DeleteAllItems();

        std::optional<size_t> targetRow;
        for (size_t row = 0; row < m_visibleIndices.size(); ++row) {
            const size_t draftIdx = m_visibleIndices[row];
            const auto& d = m_drafts[draftIdx];
            wxVector<wxVariant> rowData;
            rowData.push_back(wxVariant(wxstr(std::to_string(row + 1))));
            rowData.push_back(wxVariant(wxstr(d.name)));
            rowData.push_back(wxVariant(wxstr(std::to_string(d.version))));
            rowData.push_back(wxVariant(wxstr(GetDataSourceBadge(d.definitionMode))));
            rowData.push_back(wxVariant(d.isDefault));
            m_table->AppendItem(rowData, static_cast<wxUIntPtr>(draftIdx));
            if (d.draftId == m_currentDraftId) {
                targetRow = row;
            }
        }

        if (m_visibleIndices.empty()) {
            m_currentDraftId = 0;
            if (m_tableStore) {
                m_tableStore->SetActiveDraftIndex(std::nullopt);
            }
            m_detailPanel->ClearForm();
            m_table->Refresh();
            m_ignoreTableSelection = false;
            return;
        }

        const size_t resolvedRow = targetRow.value_or(0u);
        m_table->SelectRow(static_cast<unsigned int>(resolvedRow));
        const wxDataViewItem item = m_table->RowToItem(static_cast<int>(resolvedRow));
        if (item.IsOk()) {
            m_table->EnsureVisible(item);
        }
        ResizeTableColumns();
        m_ignoreTableSelection = false;

        SelectDraftIndex(m_visibleIndices[resolvedRow]);
    }

    bool ClientConfigDialog::EnsureDetectionIdleOrWarn()
    {
        const bool pending = m_detailPanel && m_detailPanel->HasPendingDetection();
        if (CanSwitchOrCommitClientDraft(pending)) {
            return true;
        }
        if (m_statusBadge) {
            m_statusBadge->SetStatus("Wait for client asset detection to finish before switching or saving.", StatusSeverity::Warning);
        }
        return false;
    }

    void ClientConfigDialog::SelectDraftIndex(size_t draftIndex)
    {
        if (draftIndex >= m_drafts.size()) {
            if (m_tableStore) {
                m_tableStore->SetActiveDraftIndex(std::nullopt);
                m_table->Refresh();
            }
            m_detailPanel->ClearForm();
            return;
        }
        if (m_currentDraftId != 0 && m_currentDraftId != m_drafts[draftIndex].draftId) {
            if (!EnsureDetectionIdleOrWarn()) {
                SelectTableRowForDraftId(m_currentDraftId);
                return;
            }
            m_detailPanel->CommitUiToDraft();
        }
        auto& target = m_drafts[draftIndex];
        m_currentDraftId = target.draftId;
        if (m_tableStore) {
            m_tableStore->SetActiveDraftIndex(draftIndex);
            m_table->Refresh();
        }
        if (target.isNewWorkflow) {
            m_detailPanel->PrepareForNewClient(&target);
        } else {
            m_detailPanel->LoadFromDraft(&target);
        }
    }

    ClientConfigDraft* ClientConfigDialog::CurrentDraft()
    {
        for (auto& d : m_drafts) {
            if (d.draftId == m_currentDraftId) {
                return &d;
            }
        }
        return nullptr;
    }

    void ClientConfigDialog::SelectTableRowForDraftId(uint64_t draftId)
    {
        if (!m_table) {
            return;
        }
        m_ignoreTableSelection = true;
        for (int row = 0; row < m_table->GetItemCount(); ++row) {
            const wxDataViewItem item = m_table->RowToItem(row);
            if (!item.IsOk()) {
                continue;
            }
            const size_t idx = static_cast<size_t>(m_table->GetItemData(item));
            if (idx < m_drafts.size() && m_drafts[idx].draftId == draftId) {
                m_table->SelectRow(static_cast<unsigned int>(row));
                m_table->EnsureVisible(item);
                break;
            }
        }
        m_ignoreTableSelection = false;
    }

    void ClientConfigDialog::OnAddClient()
    {
        if (!EnsureDetectionIdleOrWarn()) {
            return;
        }
        if (m_currentDraftId != 0 && m_detailPanel) {
            m_detailPanel->CommitUiToDraft();
            m_detailPanel->DetachDraft();
        }

        ClientConfigDraft newDraft;
        newDraft.draftId = m_nextDraftId++;
        newDraft.sessionAdded = true;
        newDraft.dirty = true;
        newDraft.isNewWorkflow = true;
        newDraft.definitionMode = ItemDefinitionMode::DatOtb;
        newDraft.version = 0;

        std::string uniqueName = "New Client";
        int suffix = 1;
        while (std::any_of(m_drafts.begin(), m_drafts.end(), [&](const ClientConfigDraft& d) { return d.name == uniqueName; })) {
            uniqueName = std::format("New Client {}", suffix++);
        }
        newDraft.name = uniqueName;
        newDraft.otbmVersions = {4};

        m_drafts.push_back(std::move(newDraft));
        m_currentDraftId = m_drafts.back().draftId;
        RebuildTable();
    }

    void ClientConfigDialog::OnDuplicateClient()
    {
        auto* cur = CurrentDraft();
        if (!cur || !EnsureDetectionIdleOrWarn()) {
            return;
        }
        if (m_detailPanel) {
            m_detailPanel->CommitUiToDraft();
            m_detailPanel->DetachDraft();
        }

        ClientConfigDraft dup = *cur;
        dup.draftId = m_nextDraftId++;
        dup.existedInRegistry = false;
        dup.originalName.clear();
        dup.sessionAdded = true;
        dup.dirty = true;
        dup.isDefault = false;
        dup.name = cur->name + " (copy)";

        m_drafts.push_back(std::move(dup));
        m_currentDraftId = m_drafts.back().draftId;
        RebuildTable();
    }

    void ClientConfigDialog::OnDeleteClient()
    {
        auto* cur = CurrentDraft();
        if (!cur) {
            return;
        }
        if (const auto* loaded = g_version.getLoadedVersion(); loaded && cur->existedInRegistry && cur->originalName == loaded->getName()) {
            DialogUtil::PopupDialog(
                this, "Cannot Delete Active Client",
                wxstr(std::format("Client '{}' is currently loaded by an open map. Close maps before removing it.", cur->name)),
                wxOK | wxICON_WARNING
            );
            return;
        }
        const int res = DialogUtil::PopupDialog(
            this, "Confirm Delete", wxstr(std::format("Remove client configuration '{}'?", cur->name)), wxYES_NO | wxICON_WARNING
        );
        if (res != wxID_YES) {
            return;
        }

        const uint64_t removeId = cur->draftId;
        if (m_detailPanel) {
            m_detailPanel->DetachDraft();
        }
        std::erase_if(m_drafts, [removeId](const ClientConfigDraft& d) { return d.draftId == removeId; });
        m_currentDraftId = 0;
        RebuildTable();
    }

    void ClientConfigDialog::ResizeTableColumns()
    {
        if (!m_table || m_table->GetColumnCount() < 5) {
            return;
        }
        const int clientW = m_table->GetClientSize().GetWidth();
        if (clientW <= 0) {
            return;
        }
        const int fixedW = m_table->GetColumn(0)->GetWidth() + m_table->GetColumn(2)->GetWidth() + m_table->GetColumn(3)->GetWidth()
            + m_table->GetColumn(4)->GetWidth();
        const int nameW = std::max(FromDIP(100), clientW - fixedW);
        if (m_table->GetColumn(1)->GetWidth() != nameW) {
            m_table->GetColumn(1)->SetWidth(nameW);
        }
    }

    void ClientConfigDialog::RefreshTheme()
    {
        Freeze();
        const wxColour textCol = Theme::Get(Theme::Role::Text);
        const wxColour onAccentCol = Theme::Get(Theme::Role::TextOnAccent);
        SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        SetForegroundColour(textCol);

        if (m_clientsBox) {
            m_clientsBox->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
            m_clientsBox->SetForegroundColour(textCol);
            m_clientsBox->Refresh();
        }
        if (m_addBtn) {
            m_addBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_PLUS, onAccentCol));
            ApplyThemeButtonStyle(m_addBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        }
        if (m_toolbarHighlight) {
            m_toolbarHighlight->RefreshTheme();
        }
        if (m_footerDivider) {
            m_footerDivider->SetBackgroundColour(Theme::Get(Theme::Role::Border));
            m_footerDivider->Refresh();
        }
        if (m_dupBtn) {
            m_dupBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_COPY, textCol));
            ApplyThemeButtonStyle(m_dupBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        if (m_delBtn) {
            m_delBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_TRASH_CAN, textCol));
            ApplyThemeButtonStyle(m_delBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        if (m_table) {
            m_table->SetBackgroundColour(Theme::Get(Theme::Role::Background));
            m_table->SetForegroundColour(textCol);
            m_table->SetAlternateRowColour(Theme::Get(Theme::Role::Background));
            m_table->Refresh();
        }
        if (m_detailPanel) {
            m_detailPanel->RefreshTheme();
        }
        if (m_statusBadge) {
            m_statusBadge->RefreshTheme();
        }
        if (m_applyBtn) {
            m_applyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SYNC, textCol));
            ApplyThemeButtonStyle(m_applyBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        if (m_saveBtn) {
            m_saveBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_FLOPPY_DISK, onAccentCol));
            ApplyThemeButtonStyle(m_saveBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        }
        if (m_closeBtn) {
            m_closeBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK, textCol));
            ApplyThemeButtonStyle(m_closeBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        Thaw();
        Refresh();
    }

    bool ClientConfigDialog::CommitDraftsToRegistry(bool saveToDisk)
    {
        m_lastCommitModifiedActiveAssets = false;
        if (!EnsureDetectionIdleOrWarn()) {
            return false;
        }

        if (m_currentDraftId != 0 && m_detailPanel) {
            m_detailPanel->CommitUiToDraft();
        }

        const auto validation = ValidateClientDrafts(m_drafts);
        if (!validation.valid) {
            if (validation.invalidIndex) {
                SelectDraftIndex(*validation.invalidIndex);
                SelectTableRowForDraftId(m_currentDraftId);
            }
            DialogUtil::PopupDialog(this, wxstr(validation.title), wxstr(validation.message), wxOK | wxICON_ERROR);
            if (m_statusBadge) {
                m_statusBadge->SetStatus(wxstr(validation.message), StatusSeverity::Error);
            }
            return false;
        }

        if (const auto* loaded = g_version.getLoadedVersion()) {
            for (const auto& d : m_drafts) {
                if (d.existedInRegistry && d.originalName == loaded->getName() && d.name != d.originalName) {
                    DialogUtil::PopupDialog(
                        this, "Active Client In Use",
                        wxstr(std::format("Cannot rename '{}' while a map using it is currently open.", d.originalName)),
                        wxOK | wxICON_WARNING
                    );
                    return false;
                }
            }
        }

        // Persist staged records and default version before mutating the live ClientVersion registry.
        if (saveToDisk) {
            const auto staged = StageProfileRecordsFromDrafts(m_drafts);
            const auto savePath = FileSystem::GetSavedClientsSavePath();
            const auto diskBackup = CaptureSavedFileBackup(savePath);
            if (!ClientVersion::saveProfileRecords(staged.records)) {
                if (m_statusBadge) {
                    m_statusBadge->SetStatus("Save failed. Check write permissions.", StatusSeverity::Error);
                }
                DialogUtil::PopupDialog(
                    this, "Save Error", "Failed to save client configuration to saved_clients.toml.", wxOK | wxICON_ERROR
                );
                return false;
            }
            const int prevDefaultVersion = g_settings.getInteger(Config::DEFAULT_CLIENT_VERSION);
            g_settings.setInteger(Config::DEFAULT_CLIENT_VERSION, staged.defaultProtocolId);
            if (!g_settings.save()) {
                g_settings.setInteger(Config::DEFAULT_CLIENT_VERSION, prevDefaultVersion);
                const bool rolledBack = diskBackup.has_value() && RestoreSavedFileBackup(savePath, *diskBackup);
                if (m_statusBadge) {
                    m_statusBadge->SetStatus(
                        rolledBack ? "Failed to update config.toml; reverted saved_clients.toml."
                                   : "Saved profiles, but failed to update config.toml.",
                        StatusSeverity::Error
                    );
                }
                DialogUtil::PopupDialog(
                    this, "Settings Save Error",
                    rolledBack ? "Failed to update default client in config.toml. Reverted saved_clients.toml to preserve consistency."
                               : "Saved client profiles, but failed to update default client in config.toml.",
                    wxOK | wxICON_ERROR
                );
                return false;
            }
        }

        // 1. Remove registry entries that are no longer in drafts (protecting currently loaded version).
        std::unordered_set<std::string> retainedOriginalNames;
        for (const auto& d : m_drafts) {
            if (d.existedInRegistry && !d.originalName.empty()) {
                retainedOriginalNames.insert(d.originalName);
            }
        }
        const std::string activeLoadedName = g_version.getLoadedVersion() ? g_version.getLoadedVersion()->getName() : std::string {};
        for (const auto* existing : ClientVersion::getAll()) {
            if (existing && !retainedOriginalNames.contains(existing->getName()) && existing->getName() != activeLoadedName) {
                ClientVersion::removeVersion(existing->getName());
            }
        }

        // 2. Snapshot pointers by original name before mutating any names (handles name swaps and preserves loaded pointers).
        std::unordered_map<std::string, ClientVersion*> existingByOriginalName;
        for (auto* existing : ClientVersion::getAll()) {
            if (existing) {
                existingByOriginalName.emplace(existing->getName(), existing);
            }
        }

        // 3. Update existing entries and add new entries.
        ClientVersion* newDefault = nullptr;
        for (auto& d : m_drafts) {
            ClientVersion* target = nullptr;
            if (d.existedInRegistry && !d.originalName.empty()) {
                if (auto it = existingByOriginalName.find(d.originalName); it != existingByOriginalName.end()) {
                    target = it->second;
                }
            }
            if (!target) {
                OtbVersion otb {d.name, static_cast<OtbFormatVersion>(d.otbMajor), static_cast<OtbVersionID>(d.otbId)};
                auto created = std::make_unique<ClientVersion>(otb, d.name, wxstr(d.dataDirectory));
                target = created.get();
                ClientVersion::addVersion(std::move(created));
            }
            if (const auto* loaded = g_version.getLoadedVersion(); loaded == target) {
                m_lastCommitModifiedActiveAssets = DidLoadedAssetsChange(g_version.getLoadedAssetSnapshot(), d);
            }
            ApplyDraftToClientVersion(d, *target);
            target->clearDirty();
            target->backup();
            d.existedInRegistry = true;
            d.originalName = d.name;
            d.dirty = false;
            d.isNewWorkflow = false;
            if (d.isDefault) {
                newDefault = target;
            }
        }

        ClientVersion::setLatestVersion(newDefault);
        if (!saveToDisk) {
            g_settings.setInteger(Config::DEFAULT_CLIENT_VERSION, newDefault ? newDefault->getProtocolID() : 0);
        } else if (m_lastCommitModifiedActiveAssets) {
            DialogUtil::PopupDialog(
                this, "Reload Required",
                "Client configuration saved. Asset changes for the currently loaded client will take effect after reloading data or "
                "reopening the map.",
                wxOK | wxICON_INFORMATION
            );
        }

        m_detailPanel->MarkSaved();
        RebuildTable();
        return true;
    }

    void ClientConfigDialog::OnApply()
    {
        if (CommitDraftsToRegistry(false)) {
            if (m_statusBadge) {
                if (m_lastCommitModifiedActiveAssets) {
                    m_statusBadge->SetStatus(
                        "Applied in memory; reload data or reopen map to apply active client asset changes", StatusSeverity::Warning
                    );
                } else {
                    m_statusBadge->SetStatus("Applied in memory (click Save to write saved_clients.toml)", StatusSeverity::Success);
                }
            }
        }
    }

    void ClientConfigDialog::OnSave()
    {
        if (!CommitDraftsToRegistry(true)) {
            return;
        }
        if (IsModal()) {
            EndModal(wxID_OK);
        } else {
            Destroy();
        }
    }

    void ClientConfigDialog::OnCloseButton()
    {
        if (IsModal()) {
            EndModal(wxID_CANCEL);
        } else {
            Destroy();
        }
    }

} // namespace rme::ui::dialogs
