// SPDX-License-Identifier: MIT
#include "ui/dialogs/client_config/client_detail_panel.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <ranges>
#include <thread>

#include <wx/sizer.h>

#include "app/client_asset_detector.h"
#include "app/client_config/client_asset_resolver.h"
#include "app/client_version.h"
#include "app/definitions.h"
#include "ui/controls/choice_wheel_guard.h"
#include "ui/controls/field_highlight_controller.h"
#include "ui/controls/path_picker_row.h"
#include "ui/controls/section_box.h"
#include "ui/controls/segmented_control.h"
#include "ui/dialogs/client_config/custom_version_dialog.h"
#include "ui/theme.h"
#include "util/common.h"
#include "util/file_system.h"

namespace rme::ui::dialogs {

    namespace {

        using namespace rme::app::client_config;
        using namespace rme::ui::controls;

        uint32_t ParseUInt(wxString raw)
        {
            return ParseUInt32(nstr(raw)).value_or(0u);
        }

        std::filesystem::path WxPathToFs(const wxString& raw)
        {
            return std::filesystem::path(raw.ToStdWstring());
        }

        wxString Utf8ToWx(std::string_view s)
        {
            return wxString::FromUTF8(s.data(), s.size());
        }

    } // namespace

    ClientDetailPanel::ClientDetailPanel(wxWindow* parent) :
        wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL),
        m_highlight(std::make_unique<FieldHighlightController>())
    {
        SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        SetScrollRate(0, FromDIP(18));
        BuildUi();
        Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {
            e.Skip();
            FitInside();
        });
    }

    ClientDetailPanel::~ClientDetailPanel()
    {
        if (m_aliveFlag) {
            m_aliveFlag->store(false);
        }
        m_highlight.reset();
    }

    void ClientDetailPanel::SetTemplatesProvider(std::function<std::vector<ClientConfigDraft>()> provider)
    {
        m_templatesProvider = std::move(provider);
    }

    void ClientDetailPanel::SetOnDraftMutated(DraftMutatedCallback cb)
    {
        m_onDraftMutated = std::move(cb);
    }

    void ClientDetailPanel::SetOnStatusMessage(StatusCallback cb)
    {
        m_onStatus = std::move(cb);
    }

    void ClientDetailPanel::SetOnDefaultToggled(DefaultToggledCallback cb)
    {
        m_onDefaultToggled = std::move(cb);
    }

    void ClientDetailPanel::BuildUi()
    {
        auto* root = new wxBoxSizer(wxVERTICAL);

        const auto clientDirHint = [this]() -> wxString { return m_clientPathRow ? m_clientPathRow->GetPath() : wxString(); };

        // Section 1: Identity
        m_identitySec = std::make_unique<SectionBox>(this, "Identity", 125, SectionBox::LabelAlign::Left);
        auto* idHost = m_identitySec->Host();

        m_sourceSeg = new SegmentedControl(idHost);
        m_sourceSeg->AddItem("OTB", true);
        m_sourceSeg->AddItem("SRV", true);
        m_sourceSeg->AddItem("DAT", true);
        m_sourceSeg->AddItem("PROTO", true);
        m_sourceSeg->SetCurrentIndex(0, false);
        m_highlight->RegisterDefaultBase(m_sourceSeg, Theme::Role::Surface, HighlightStyle::StaticLabelText);
        m_identitySec->AddFormRow(
            "Item Data Source:", m_sourceSeg, false,
            "Select item definitions format: OTB (Tibia.dat/.spr + items.otb), SRV (items.otb/.xml server-only), DAT (.dat/.spr only), or "
            "PROTO (Tibia 11+ catalog/appearances)."
        );

        auto* verRow = new wxBoxSizer(wxHORIZONTAL);
        m_versionHighlightFrame = new wxPanel(idHost, wxID_ANY);
        m_versionHighlightFrame->SetBackgroundColour(idHost->GetBackgroundColour());
        m_versionChoice = new wxChoice(m_versionHighlightFrame, wxID_ANY);
        m_versionChoice->SetMinSize(FromDIP(wxSize(185, 28)));
        m_versionChoice->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_versionChoice->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_versionChoice->SetToolTip("Tibia client version template controlling .dat/.spr parser layout and protocol compatibility.");
        DisableMouseWheelOnDropdown(m_versionChoice);
        auto* verFrameSizer = new wxBoxSizer(wxVERTICAL);
        verFrameSizer->Add(m_versionChoice, wxSizerFlags(1).Expand().Border(wxALL, FromDIP(2)));
        m_versionHighlightFrame->SetSizer(verFrameSizer);
        m_highlight->RegisterDefaultBase(m_versionHighlightFrame, Theme::Role::Surface, HighlightStyle::BorderFrame);
        verRow->Add(m_versionHighlightFrame, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(10)));

        m_parserLabel = new wxStaticText(idHost, wxID_ANY, "Unknown Parser");
        m_parserLabel->SetFont(Theme::GetFont(9, true));
        m_parserLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_parserLabel->SetBackgroundColour(idHost->GetBackgroundColour());
        m_parserLabel->SetToolTip("Asset parser family detected for the selected Client Version.");
        verRow->Add(m_parserLabel, wxSizerFlags().CenterVertical());
        verRow->AddStretchSpacer();
        m_identitySec->AddFormSizerRow(
            "Client Version:", verRow, true, "Tibia client version template controlling .dat/.spr parser layout and protocol compatibility."
        );

        m_nameEdit = new wxTextCtrl(idHost, wxID_ANY);
        m_nameEdit->SetMinSize(wxSize(-1, FromDIP(28)));
        m_nameEdit->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_nameEdit->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_highlight->RegisterDefaultBase(m_nameEdit);
        m_identitySec->AddFormRow("Name:", m_nameEdit, true, "Display name for this client profile in version menus and map properties.");

        m_descEdit = new wxTextCtrl(idHost, wxID_ANY);
        m_descEdit->SetMinSize(wxSize(-1, FromDIP(28)));
        m_descEdit->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_descEdit->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_highlight->RegisterDefaultBase(m_descEdit);
        m_identitySec->AddFormRow(
            "Description:", m_descEdit, true, "Optional notes describing this client profile or custom server setup."
        );

        root->Add(m_identitySec->Sizer(), wxSizerFlags().Expand().Border(wxRIGHT, FromDIP(4)).Border(wxBOTTOM, FromDIP(8)));

        // Section 2: Files & Paths
        m_filesSec = std::make_unique<SectionBox>(this, "Files & Paths", 125, SectionBox::LabelAlign::Left);
        auto* filesHost = m_filesSec->Host();

        m_clientPathRow = new PathPickerRow(filesHost, true);
        m_highlight->RegisterDefaultBase(m_clientPathRow->TextCtrl());
        m_highlight->RegisterDefaultBase(m_clientPathRow->BrowseButton(), Theme::Role::SecondaryButton);
        m_filesSec->AddFormRow(
            "Client Path:", m_clientPathRow, true,
            "Root folder of your Tibia client; selecting a folder automatically scans for .dat, .spr, .otb, signatures, and flags."
        );

        m_dataDirRow = new PathPickerRow(filesHost, true);
        m_dataDirRow->SetFallbackDirHint(clientDirHint);
        m_highlight->RegisterDefaultBase(m_dataDirRow->TextCtrl());
        m_filesSec->AddFormRow(
            "Data Directory:", m_dataDirRow, true,
            "Relative or full RME brush/materials directory under data/ used for this client version (e.g. data/760)."
        );

        m_metadataFileRow = new PathPickerRow(filesHost, false, "Metadata files (*.dat)|*.dat|All files (*.*)|*.*");
        m_metadataFileRow->SetFallbackDirHint(clientDirHint);
        m_highlight->RegisterDefaultBase(m_metadataFileRow->TextCtrl());
        m_filesSec->AddFormRow(
            "Metadata File:", m_metadataFileRow, true,
            "Path to client Tibia.dat metadata file (or appearances.dat directory/file for PROTO clients)."
        );

        m_spritesFileRow = new PathPickerRow(filesHost, false, "Sprites / Catalog (*.spr;*.json)|*.spr;*.json|All files (*.*)|*.*");
        m_spritesFileRow->SetFallbackDirHint(clientDirHint);
        m_highlight->RegisterDefaultBase(m_spritesFileRow->TextCtrl());
        m_filesSec->AddFormRow(
            "Sprites File:", m_spritesFileRow, true,
            "Path to client Tibia.spr sprite archive (or catalog-content.json for Tibia 11+ PROTO assets)."
        );

        m_itemsDbRow = new PathPickerRow(filesHost, false, "Items database (*.otb)|*.otb|All files (*.*)|*.*");
        m_itemsDbRow->SetFallbackDirHint(clientDirHint);
        m_highlight->RegisterDefaultBase(m_itemsDbRow->TextCtrl());
        m_filesSec->AddFormRow(
            "Items Database:", m_itemsDbRow, true, "Path to server items.otb mapping file linking server item IDs to client sprite IDs."
        );

        root->Add(m_filesSec->Sizer(), wxSizerFlags().Expand().Border(wxRIGHT, FromDIP(4)).Border(wxBOTTOM, FromDIP(8)));

        // Section 3 & 4: Compatibility + Signatures side-by-side
        m_pairRowSizer = new wxBoxSizer(wxHORIZONTAL);

        m_compatSec = std::make_unique<SectionBox>(this, "Compatibility", 104, SectionBox::LabelAlign::Left);
        auto* compatHost = m_compatSec->Host();
        auto makeSmallField = [this](wxWindow* host, int widthDip) {
            auto* ctrl = new wxTextCtrl(host, wxID_ANY);
            ctrl->SetMinSize(FromDIP(wxSize(widthDip, 28)));
            ctrl->SetBackgroundColour(Theme::Get(Theme::Role::Background));
            ctrl->SetForegroundColour(Theme::Get(Theme::Role::Text));
            m_highlight->RegisterDefaultBase(ctrl);
            return ctrl;
        };
        m_otbIdEdit = makeSmallField(compatHost, 110);
        m_otbMajorEdit = makeSmallField(compatHost, 110);
        m_otbmEdit = makeSmallField(compatHost, 110);
        m_compatSec->AddFormRow(
            "OTB ID:", m_otbIdEdit, true, "Expected items.otb client version identifier (e.g. Client ID field inside OTB)."
        );
        m_compatSec->AddFormRow("Major:", m_otbMajorEdit, true, "Expected items.otb major format version number.");
        m_compatSec->AddFormRow("OTBM:", m_otbmEdit, true, "Comma-separated supported OTBM map versions (e.g. 1 or 1, 2, 3, 4).");
        m_pairRowSizer->Add(m_compatSec->Sizer(), wxSizerFlags(1).Expand().Border(wxRIGHT, FromDIP(8)));

        m_sigsSec = std::make_unique<SectionBox>(this, "Signatures", 104, SectionBox::LabelAlign::Left);
        auto* sigsHost = m_sigsSec->Host();
        m_datSigEdit = makeSmallField(sigsHost, 110);
        m_sprSigEdit = makeSmallField(sigsHost, 110);
        m_sigsSec->AddFormRow(
            "DAT Signature:", m_datSigEdit, true, "Expected 32-bit hexadecimal signature of Tibia.dat for asset verification."
        );
        m_sigsSec->AddFormRow(
            "SPR Signature:", m_sprSigEdit, true, "Expected 32-bit hexadecimal signature of Tibia.spr for asset verification."
        );
        m_pairRowSizer->Add(m_sigsSec->Sizer(), wxSizerFlags(1).Expand());

        root->Add(m_pairRowSizer, wxSizerFlags().Expand().Border(wxRIGHT, FromDIP(4)).Border(wxBOTTOM, FromDIP(8)));

        // Section 5: Features
        m_featsSec = std::make_unique<SectionBox>(this, "Features", 125, SectionBox::LabelAlign::Left);
        auto* featsHost = m_featsSec->Host();
        auto makeCheck = [this](wxWindow* host, const wxString& label, const wxString& tooltip) {
            auto* chk = new wxCheckBox(host, wxID_ANY, wxEmptyString);
            chk->SetLabelText(label);
            chk->SetMinSize(wxSize(-1, FromDIP(22)));
            chk->SetForegroundColour(Theme::Get(Theme::Role::Text));
            chk->SetBackgroundColour(host->GetBackgroundColour());
            if (!tooltip.IsEmpty()) {
                chk->SetToolTip(tooltip);
            }
            m_highlight->RegisterDefaultBase(chk, Theme::Role::Surface, HighlightStyle::StaticLabelText);
            return chk;
        };
        m_transparencyChk = makeCheck(featsHost, "Transparency", "Enable full alpha-channel sprite transparency in Tibia.spr.");
        m_extendedChk = makeCheck(featsHost, "Extended", "Use 32-bit sprite IDs in .dat/.spr instead of legacy 16-bit IDs.");
        m_frameDurationsChk
            = makeCheck(featsHost, "Frame Durations", "Read per-frame animation duration tables from Tibia.dat (clients 10.50+).");
        m_frameGroupsChk = makeCheck(
            featsHost, "Frame Groups", "Support separate Idle and Walking animation frame groups for outfits (clients 10.57+)."
        );

        auto* featGrid = new wxFlexGridSizer(2, FromDIP(8), FromDIP(48));
        featGrid->Add(m_transparencyChk, wxSizerFlags().Align(wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL));
        featGrid->Add(m_extendedChk, wxSizerFlags().Align(wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL));
        featGrid->Add(m_frameDurationsChk, wxSizerFlags().Align(wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL));
        featGrid->Add(m_frameGroupsChk, wxSizerFlags().Align(wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL));
        m_featsSec->AddFullSizerRow(featGrid, 2);

        root->Add(m_featsSec->Sizer(), wxSizerFlags().Expand().Border(wxRIGHT, FromDIP(4)).Border(wxBOTTOM, FromDIP(8)));

        // Section 6: Default Client
        m_defaultSec = std::make_unique<SectionBox>(this, "Default Client", 125, SectionBox::LabelAlign::Left);
        auto* defaultHost = m_defaultSec->Host();
        m_setDefaultChk = makeCheck(
            defaultHost, "Set this client as default", "Use this client profile by default when creating new maps or starting the editor."
        );
        m_defaultSec->AddFullRow(m_setDefaultChk, 2);

        root->Add(m_defaultSec->Sizer(), wxSizerFlags().Expand().Border(wxRIGHT, FromDIP(4)));

        SetSizer(root);
        FitInside();

        // Bind events
        m_sourceSeg->Bind(EVT_SEGMENTED_CONTROL_CHANGED, [this](wxCommandEvent&) { OnDataSourceChanged(); });
        m_versionChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { OnVersionChoiceChanged(); });
        m_nameEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                m_currentDraft->name = nstr(m_nameEdit->GetValue().Trim(true).Trim(false));
                MarkFieldEdited(m_nameEdit, "name");
            }
        });
        m_descEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                m_currentDraft->description = nstr(m_descEdit->GetValue());
                MarkFieldEdited(m_descEdit, "description");
            }
        });

        m_clientPathRow->Bind(EVT_PATH_PICKER_CHANGED, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                ClearAutoItemsDbProvenance();
                MarkFieldEdited(m_clientPathRow->TextCtrl(), "clientPath");
            }
        });
        m_clientPathRow->Bind(EVT_PATH_PICKER_COMMITTED, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                RunAsyncDetection();
            }
        });
        m_dataDirRow->Bind(EVT_PATH_PICKER_CHANGED, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                m_currentDraft->dataDirUserOverwritten = true;
                MarkFieldEdited(m_dataDirRow->TextCtrl(), "dataDirectory");
            }
        });
        m_dataDirRow->Bind(EVT_PATH_PICKER_COMMITTED, [this](wxCommandEvent&) { OnDataDirectoryCommitted(); });
        m_metadataFileRow->Bind(EVT_PATH_PICKER_COMMITTED, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                MarkFieldEdited(m_metadataFileRow->TextCtrl(), "metadataFile");
                RunAsyncDetection();
            }
        });
        m_spritesFileRow->Bind(EVT_PATH_PICKER_COMMITTED, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                MarkFieldEdited(m_spritesFileRow->TextCtrl(), "spritesFile");
                RunAsyncDetection();
            }
        });
        m_itemsDbRow->Bind(EVT_PATH_PICKER_CHANGED, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                m_currentDraft->itemsDbPath = nstr(m_itemsDbRow->GetPath().Trim(true).Trim(false));
                m_currentDraft->itemsDbUserOverwritten = !m_currentDraft->itemsDbPath.empty();
                MarkFieldEdited(m_itemsDbRow->TextCtrl(), "itemsDb");
            }
        });

        m_otbIdEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MarkFieldEdited(m_otbIdEdit, "otbId"); });
        m_otbMajorEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MarkFieldEdited(m_otbMajorEdit, "otbMajor"); });
        m_otbmEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MarkFieldEdited(m_otbmEdit, "otbm"); });
        m_datSigEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MarkFieldEdited(m_datSigEdit, "datSig"); });
        m_sprSigEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MarkFieldEdited(m_sprSigEdit, "sprSig"); });

        m_transparencyChk->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { MarkFieldEdited(m_transparencyChk, "transparency"); });
        m_extendedChk->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { MarkFieldEdited(m_extendedChk, "extended"); });
        m_frameDurationsChk->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { MarkFieldEdited(m_frameDurationsChk, "frameDurations"); });
        m_frameGroupsChk->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { MarkFieldEdited(m_frameGroupsChk, "frameGroups"); });
        m_setDefaultChk->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            if (!m_updatingForm && m_currentDraft) {
                m_currentDraft->isDefault = m_setDefaultChk->GetValue();
                MarkFieldEdited(m_setDefaultChk, "setDefault");
                if (m_onDefaultToggled) {
                    m_onDefaultToggled(m_currentDraft->draftId, m_currentDraft->isDefault);
                }
            }
        });
    }

    void ClientDetailPanel::ApplyVersionEntries(std::vector<VersionComboEntry> entries)
    {
        m_versionChoice->Clear();
        m_versionEntries = std::move(entries);

        for (const auto& entry : m_versionEntries) {
            if (entry.isPlaceholder) {
                m_versionChoice->Append("Select version...");
            } else if (entry.isCustomAction) {
                m_versionChoice->Append("<Custom...>");
            } else {
                const std::string verStr = std::to_string(entry.version);
                const wxString label = (entry.templateName.empty() || entry.templateName == verStr)
                    ? wxstr(verStr)
                    : wxstr(std::format("{} ({})", verStr, entry.templateName));
                m_versionChoice->Append(label);
            }
        }
    }

    void ClientDetailPanel::ClearAutoItemsDbProvenance()
    {
        m_autoItemsDbFromClientPath = false;
        if (!m_currentDraft || m_currentDraft->itemsDbUserOverwritten) {
            return;
        }
        m_currentDraft->itemsDbPath.clear();
        if (m_itemsDbRow && !m_itemsDbRow->GetPath().IsEmpty()) {
            const bool prevUpdating = m_updatingForm;
            m_updatingForm = true;
            m_itemsDbRow->Clear();
            m_updatingForm = prevUpdating;
        }
    }

    void ClientDetailPanel::PopulateVersionCombo(DataSourceKind source, bool includePlaceholder)
    {
        const std::vector<ClientConfigDraft> templates = m_templatesProvider ? m_templatesProvider() : std::vector<ClientConfigDraft> {};
        ApplyVersionEntries(BuildVersionComboEntries(templates, source, includePlaceholder));
    }

    void ClientDetailPanel::UpdateParserBadge(uint32_t version, bool isProtobuf)
    {
        if (!m_parserLabel) {
            return;
        }
        if (version == 0 && !isProtobuf) {
            m_parserLabel->SetLabelText("Unknown Parser");
            m_parserLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        } else {
            m_parserLabel->SetLabelText(wxstr(std::format("Parser: {}", GetParserDisplayName(version, isProtobuf))));
            m_parserLabel->SetForegroundColour(Theme::Get(Theme::Role::Accent));
        }
        m_parserLabel->GetParent()->Layout();
    }

    void ClientDetailPanel::UpdateDataSourceControls(DataSourceKind source)
    {
        const bool isDat = (source == DataSourceKind::Dat);
        const bool isProto = (source == DataSourceKind::Proto);
        const bool preserveProtoOtb = m_currentDraft && m_currentDraft->definitionMode == ItemDefinitionMode::ProtobufOtb;
        const bool noOtb = isDat || (isProto && !preserveProtoOtb);

        m_itemsDbRow->SetEditableAndEnabled(!noOtb);
        if (noOtb) {
            m_itemsDbRow->Clear();
            m_itemsDbRow->SetHint("");
        } else {
            m_itemsDbRow->SetHint("");
        }
        if (m_filesSec) {
            m_filesSec->SetRowVisible(m_itemsDbRow, !noOtb);
        }

        m_datSigEdit->Enable(!isProto);
        m_sprSigEdit->Enable(!isProto);
        if (isProto) {
            m_metadataFileRow->SetHint("assets/appearances.dat");
            m_spritesFileRow->SetHint("assets/catalog-content.json");
        } else {
            m_metadataFileRow->SetHint("Tibia.dat");
            m_spritesFileRow->SetHint("Tibia.spr");
        }
        Layout();
        FitInside();
    }

    void ClientDetailPanel::InvalidatePendingDetection()
    {
        ++m_activeDetectionRequestId;
        m_pendingDetection = false;
    }

    int ClientDetailPanel::FindVersionSelectionForDraft(const ClientConfigDraft& draft) const
    {
        const int idx = FindVersionSelectionIndex(m_versionEntries, draft.baseTemplate, draft.version, draft.isNewWorkflow);
        return idx < 0 ? wxNOT_FOUND : idx;
    }

    void ClientDetailPanel::OnDataSourceChanged()
    {
        if (!m_currentDraft || m_updatingForm) {
            return;
        }
        InvalidatePendingDetection();
        const auto kind = static_cast<DataSourceKind>(std::clamp(m_sourceSeg->GetCurrentIndex(), 0, 3));
        const std::vector<ClientConfigDraft> templates = m_templatesProvider ? m_templatesProvider() : std::vector<ClientConfigDraft> {};
        VersionComboResolution resolution = ResolveDataSourceSwitch(templates, *m_currentDraft, kind);

        UpdateDataSourceControls(kind);
        if (kind == DataSourceKind::Proto) {
            m_updatingForm = true;
            m_datSigEdit->ChangeValue("00000000");
            m_sprSigEdit->ChangeValue("00000000");
            m_transparencyChk->SetValue(true);
            m_extendedChk->SetValue(true);
            m_frameDurationsChk->SetValue(true);
            m_frameGroupsChk->SetValue(true);
            m_updatingForm = false;
        }

        m_updatingForm = true;
        ApplyVersionEntries(std::move(resolution.entries));
        if (resolution.selectedIndex >= 0 && resolution.selectedIndex < static_cast<int>(m_versionEntries.size())) {
            m_versionChoice->SetSelection(resolution.selectedIndex);
            m_lastNonCustomVersionSelection = resolution.selectedIndex;
        } else {
            m_lastNonCustomVersionSelection = wxNOT_FOUND;
        }
        m_updatingForm = false;

        UpdateParserBadge(m_currentDraft->version, m_currentDraft->isProtobuf());
        MarkFieldEdited(m_sourceSeg, "dataSource");
        if (m_currentDraft->isNewWorkflow && m_currentDraft->version == 0) {
            m_currentDraft->fieldStates["version"] = FieldVisualState::GuidedPulsing;
            m_highlight->SetState(m_versionHighlightFrame, FieldVisualState::GuidedPulsing);
            if (m_onStatus) {
                m_onStatus("Step 1: Select Client Version to continue", StatusSeverity::Warning);
            }
        }
    }

    void ClientDetailPanel::OnVersionChoiceChanged()
    {
        if (!m_currentDraft || m_updatingForm) {
            return;
        }
        InvalidatePendingDetection();
        const int sel = m_versionChoice->GetSelection();
        if (sel < 0 || sel >= static_cast<int>(m_versionEntries.size())) {
            return;
        }
        const VersionComboEntry entry = m_versionEntries[sel];
        const auto kind = static_cast<DataSourceKind>(std::clamp(m_sourceSeg->GetCurrentIndex(), 0, 3));

        if (entry.isCustomAction) {
            CustomVersionDialog dlg(this);
            if (dlg.ShowModal() == wxID_OK) {
                const std::string custName = nstr(dlg.GetVersionName());
                const uint32_t custVer = dlg.GetVersionNumber().value_or(0u);

                m_updatingForm = true;
                PopulateVersionCombo(kind, false);
                int idx = wxNOT_FOUND;
                for (size_t i = 0; i < m_versionEntries.size(); ++i) {
                    if (!m_versionEntries[i].isCustomAction && m_versionEntries[i].version == custVer) {
                        idx = static_cast<int>(i);
                        break;
                    }
                }
                if (idx == wxNOT_FOUND) {
                    const int insertPos = std::max(0, static_cast<int>(m_versionEntries.size()) - 1);
                    m_versionChoice->Insert(wxstr(std::to_string(custVer)), insertPos);
                    m_versionEntries.insert(m_versionEntries.begin() + insertPos, VersionComboEntry {.version = custVer});
                    idx = insertPos;
                }
                m_versionChoice->SetSelection(idx);
                m_lastNonCustomVersionSelection = idx;
                m_nameEdit->ChangeValue(wxstr(custName));
                m_currentDraft->version = custVer;
                m_currentDraft->name = custName;
                m_currentDraft->baseTemplate.clear();
                m_currentDraft->isNewWorkflow = false;
                m_currentDraft->dirty = true;
                m_otbIdEdit->ChangeValue(wxstr(std::to_string(m_currentDraft->otbId)));
                m_otbMajorEdit->ChangeValue(wxstr(std::to_string(m_currentDraft->otbMajor)));
                m_otbmEdit->ChangeValue(Utf8ToWx(FormatOtbmVersions(m_currentDraft->otbmVersions)));
                m_updatingForm = false;

                UpdateParserBadge(custVer, m_currentDraft->isProtobuf());
                SetExtendedSectionsVisible(true);
                m_highlight->SetState(m_versionHighlightFrame, FieldVisualState::None);
                m_highlight->SetState(m_clientPathRow->TextCtrl(), FieldVisualState::GuidedPulsing);
                m_highlight->SetState(m_clientPathRow->BrowseButton(), FieldVisualState::GuidedPulsing);
                m_currentDraft->fieldStates["version"] = FieldVisualState::None;
                m_currentDraft->fieldStates["clientPath"] = FieldVisualState::GuidedPulsing;
                if (m_onStatus) {
                    m_onStatus("Step 2: Select Client Path to auto-detect files", StatusSeverity::Warning);
                }
                if (m_onDraftMutated) {
                    m_onDraftMutated();
                }
            } else {
                m_updatingForm = true;
                int restoreIdx = m_lastNonCustomVersionSelection;
                if (restoreIdx < 0 || restoreIdx >= static_cast<int>(m_versionEntries.size())
                    || m_versionEntries[restoreIdx].isCustomAction) {
                    restoreIdx = FindVersionSelectionForDraft(*m_currentDraft);
                }
                if (restoreIdx != wxNOT_FOUND) {
                    m_versionChoice->SetSelection(restoreIdx);
                    m_lastNonCustomVersionSelection = restoreIdx;
                }
                m_updatingForm = false;
            }
            return;
        }

        m_lastNonCustomVersionSelection = sel;

        if (entry.isPlaceholder || entry.version == 0) {
            UpdateParserBadge(0, m_currentDraft->isProtobuf());
            if (m_currentDraft->isNewWorkflow) {
                SetExtendedSectionsVisible(false);
                m_highlight->SetState(m_versionHighlightFrame, FieldVisualState::GuidedPulsing);
            }
            return;
        }

        m_currentDraft->version = entry.version;
        m_currentDraft->baseTemplate = entry.templateName;
        UpdateParserBadge(entry.version, m_currentDraft->isProtobuf());
        SetExtendedSectionsVisible(true);

        if (m_templatesProvider) {
            const auto templates = m_templatesProvider();
            const ClientConfigDraft* matchedTemplate = nullptr;
            if (!entry.templateName.empty()) {
                for (const auto& tpl : templates) {
                    if (tpl.name == entry.templateName) {
                        matchedTemplate = &tpl;
                        break;
                    }
                }
            }
            if (!matchedTemplate) {
                for (const auto& tpl : templates) {
                    if (tpl.version == entry.version && ToDataSourceKind(tpl.definitionMode) == kind) {
                        matchedTemplate = &tpl;
                        break;
                    }
                }
            }
            if (!matchedTemplate) {
                for (const auto& tpl : templates) {
                    if (tpl.version == entry.version) {
                        matchedTemplate = &tpl;
                        break;
                    }
                }
            }
            if (matchedTemplate) {
                ApplyTemplateToDraft(*matchedTemplate);
            }
        }

        if (m_currentDraft->isNewWorkflow) {
            m_currentDraft->isNewWorkflow = false;
            m_highlight->SetState(m_versionHighlightFrame, FieldVisualState::None);
            m_highlight->SetState(m_clientPathRow->TextCtrl(), FieldVisualState::GuidedPulsing);
            m_highlight->SetState(m_clientPathRow->BrowseButton(), FieldVisualState::GuidedPulsing);
            m_currentDraft->fieldStates["version"] = FieldVisualState::None;
            m_currentDraft->fieldStates["clientPath"] = FieldVisualState::GuidedPulsing;
            if (m_onStatus) {
                m_onStatus("Step 2: Select Client Path to auto-detect files", StatusSeverity::Warning);
            }
        } else {
            MarkFieldEdited(m_versionHighlightFrame, "version");
        }

        m_currentDraft->dirty = true;
        if (m_onDraftMutated) {
            m_onDraftMutated();
        }
    }

    void ClientDetailPanel::ApplyTemplateToDraft(const ClientConfigDraft& tpl)
    {
        if (!m_currentDraft) {
            return;
        }
        m_updatingForm = true;

        const bool hasDefaultPlaceholder = m_currentDraft->name.empty() || m_currentDraft->name == "New Client"
            || m_currentDraft->name.starts_with("New Client ") || m_currentDraft->name.starts_with("Tibia ");
        if (hasDefaultPlaceholder) {
            m_currentDraft->name = tpl.name.starts_with("Tibia ") ? tpl.name : ("Tibia " + tpl.name);
            m_nameEdit->ChangeValue(Utf8ToWx(m_currentDraft->name));
        }
        if (m_currentDraft->description.empty() || m_currentDraft->description == "New Client") {
            m_currentDraft->description = tpl.description;
            m_descEdit->ChangeValue(Utf8ToWx(m_currentDraft->description));
        }

        m_currentDraft->otbId = tpl.otbId;
        m_currentDraft->otbMajor = tpl.otbMajor;
        m_currentDraft->otbmVersions = tpl.otbmVersions;
        m_currentDraft->datSignature = tpl.datSignature;
        m_currentDraft->sprSignature = tpl.sprSignature;
        m_currentDraft->transparency = tpl.transparency;
        m_currentDraft->extended = tpl.extended;
        m_currentDraft->frameDurations = tpl.frameDurations;
        m_currentDraft->frameGroups = tpl.frameGroups;
        if (!m_currentDraft->dataDirUserOverwritten) {
            m_currentDraft->dataDirectory = tpl.dataDirectory;
        }
        m_currentDraft->metadataFile = tpl.metadataFile;
        m_currentDraft->spritesFile = tpl.spritesFile;

        ClientAssetResolveRequest req;
        req.rawClientPath = nstr(m_clientPathRow->GetPath());
        req.rawDataDir = m_currentDraft->dataDirUserOverwritten ? nstr(m_dataDirRow->GetPath()) : std::string();
        req.fallbackDataDir = m_currentDraft->dataDirectory;
        req.fallbackMetadataFile = m_currentDraft->metadataFile;
        req.fallbackSpritesFile = m_currentDraft->spritesFile;
        req.clientVersion = m_currentDraft->version;
        req.dataSource = ToDataSourceKind(m_currentDraft->definitionMode);
        req.preserveProtobufOtb = (m_currentDraft->definitionMode == ItemDefinitionMode::ProtobufOtb);
        req.appDir = WxPathToFs(FileSystem::GetExecDirectory());
        req.dataRootDir = WxPathToFs(FileSystem::GetDataDirectory());
        const auto res = ResolveClientAssets(req);

        if (!m_currentDraft->dataDirUserOverwritten && !res.resolvedDataDir.empty()) {
            m_dataDirRow->SetPath(Utf8ToWx(res.resolvedDataDir));
        }
        if (!res.resolvedMetadataFile.empty()) {
            m_metadataFileRow->SetPath(Utf8ToWx(res.resolvedMetadataFile));
        }
        if (!res.resolvedSpritesFile.empty()) {
            m_spritesFileRow->SetPath(Utf8ToWx(res.resolvedSpritesFile));
        }
        if (!m_currentDraft->itemsDbUserOverwritten) {
            m_itemsDbRow->SetPath(Utf8ToWx(res.resolvedItemsDb));
            m_autoItemsDbFromClientPath = res.itemsDbFromClientPath;
            m_currentDraft->itemsDbPath = res.itemsDbFromClientPath ? res.resolvedItemsDb : std::string();
        }

        m_otbIdEdit->ChangeValue(wxstr(std::to_string(m_currentDraft->otbId)));
        m_otbMajorEdit->ChangeValue(wxstr(std::to_string(m_currentDraft->otbMajor)));
        m_otbmEdit->ChangeValue(Utf8ToWx(FormatOtbmVersions(m_currentDraft->otbmVersions)));
        m_datSigEdit->ChangeValue(Utf8ToWx(FormatHex8(m_currentDraft->datSignature)));
        m_sprSigEdit->ChangeValue(Utf8ToWx(FormatHex8(m_currentDraft->sprSignature)));

        m_transparencyChk->SetValue(m_currentDraft->transparency);
        m_extendedChk->SetValue(m_currentDraft->extended);
        m_frameDurationsChk->SetValue(m_currentDraft->frameDurations);
        m_frameGroupsChk->SetValue(m_currentDraft->frameGroups);

        m_updatingForm = false;
    }

    void ClientDetailPanel::OnDataDirectoryCommitted()
    {
        if (m_updatingForm || !m_currentDraft) {
            return;
        }

        const std::string dataDirText = nstr(m_dataDirRow->GetPath().Trim(true).Trim(false));
        const std::string nextDataDir = NormalizeDataDirForStorage(
            dataDirText, WxPathToFs(FileSystem::GetDataDirectory()), WxPathToFs(FileSystem::GetExecDirectory())
        );
        if (nextDataDir == m_currentDraft->dataDirectory) {
            return;
        }

        const bool wasPendingDetection = m_pendingDetection;
        InvalidatePendingDetection();

        const auto kind = static_cast<DataSourceKind>(std::clamp(m_sourceSeg->GetCurrentIndex(), 0, 3));
        const bool preserveProtoOtb = (m_currentDraft->definitionMode == ItemDefinitionMode::ProtobufOtb);
        const bool noOtb = (kind == DataSourceKind::Dat) || (kind == DataSourceKind::Proto && !preserveProtoOtb);

        m_currentDraft->dataDirectory = nextDataDir;

        if (!noOtb && !m_currentDraft->itemsDbUserOverwritten) {
            const std::filesystem::path clientPath = WxPathToFs(m_clientPathRow->GetPath().Trim(true).Trim(false));
            std::error_code ec;
            const bool hasClientItemsOtb = !clientPath.empty() && std::filesystem::exists(clientPath / "items.otb", ec);
            if (!hasClientItemsOtb) {
                ClientAssetResolveRequest req;
                req.rawDataDir = dataDirText;
                req.dataSource = kind;
                req.preserveProtobufOtb = preserveProtoOtb;
                req.appDir = WxPathToFs(FileSystem::GetExecDirectory());
                req.dataRootDir = WxPathToFs(FileSystem::GetDataDirectory());
                const auto res = ResolveClientAssets(req);
                if (!res.resolvedItemsDb.empty()) {
                    m_updatingForm = true;
                    m_itemsDbRow->SetPath(Utf8ToWx(res.resolvedItemsDb));
                    m_updatingForm = false;
                    m_autoItemsDbFromClientPath = false;
                    m_currentDraft->itemsDbPath.clear();
                    MarkFieldEdited(m_itemsDbRow->TextCtrl(), "itemsDb");
                }
            }
        }

        if (wasPendingDetection) {
            RunAsyncDetection();
        }
    }

    void ClientDetailPanel::RunAsyncDetection()
    {
        if (!m_currentDraft) {
            return;
        }
        ClearAutoItemsDbProvenance();
        CommitUiToDraft();
        m_highlight->SetState(m_clientPathRow->BrowseButton(), FieldVisualState::None);

        const uint64_t draftId = m_currentDraft->draftId;
        const uint64_t requestId = ++m_nextDetectionRequestId;
        m_activeDetectionRequestId = requestId;
        m_pendingDetection = false;

        ClientAssetResolveRequest baseReq;
        baseReq.rawClientPath = nstr(m_clientPathRow->GetPath());
        baseReq.rawDataDir = m_currentDraft->dataDirUserOverwritten ? nstr(m_dataDirRow->GetPath()) : std::string();
        baseReq.rawMetadataFile = nstr(m_metadataFileRow->GetPath());
        baseReq.rawSpritesFile = nstr(m_spritesFileRow->GetPath());
        baseReq.fallbackDataDir = m_currentDraft->dataDirectory;
        baseReq.fallbackMetadataFile = m_currentDraft->metadataFile;
        baseReq.fallbackSpritesFile = m_currentDraft->spritesFile;
        baseReq.clientVersion = m_currentDraft->version;
        baseReq.dataSource = ToDataSourceKind(m_currentDraft->definitionMode);
        baseReq.preserveProtobufOtb = (m_currentDraft->definitionMode == ItemDefinitionMode::ProtobufOtb);
        baseReq.appDir = WxPathToFs(FileSystem::GetExecDirectory());
        baseReq.dataRootDir = WxPathToFs(FileSystem::GetDataDirectory());

        // Pre-resolve client path synchronously (lightweight fs check) so ClientAssetDetector has the target dir.
        const auto preRes = ResolveClientAssets(baseReq);
        if (!preRes.valid && preRes.isError) {
            if (m_onStatus) {
                m_onStatus(Utf8ToWx(preRes.statusMessage), StatusSeverity::Error);
            }
            return;
        }

        // Build an isolated stack/heap snapshot ClientVersion (never added to ClientVersion::client_versions).
        OtbVersion otb {
            m_currentDraft->name, static_cast<OtbFormatVersion>(m_currentDraft->otbMajor), static_cast<OtbVersionID>(m_currentDraft->otbId)
        };
        auto probe = std::make_unique<ClientVersion>(otb, m_currentDraft->name, wxstr(m_currentDraft->dataDirectory));
        probe->setVersion(m_currentDraft->version);
        probe->setConfigType(toString(m_currentDraft->definitionMode));
        probe->setClientPath(preRes.resolvedClientPath.empty() ? FileName() : FileName::DirName(Utf8ToWx(preRes.resolvedClientPath)));
        probe->setMetadataFile(SanitizeAssetRelativePath(
            preRes.resolvedMetadataFile, preRes.resolvedClientPath, m_currentDraft->isProtobuf() ? "appearances.dat" : "Tibia.dat"
        ));
        probe->setSpritesFile(SanitizeAssetRelativePath(
            preRes.resolvedSpritesFile, preRes.resolvedClientPath, m_currentDraft->isProtobuf() ? "catalog-content.json" : "Tibia.spr"
        ));
        probe->setExtended(m_currentDraft->extended);
        probe->setFrameDurations(m_currentDraft->frameDurations);
        probe->setFrameGroups(m_currentDraft->frameGroups);
        probe->setTransparent(m_currentDraft->transparency);

        if (m_onStatus) {
            m_onStatus("Detecting client assets...", StatusSeverity::Warning);
        }

        m_pendingDetection = true;
        std::shared_ptr<std::atomic<bool>> alive = m_aliveFlag;
        std::thread([this, alive, draftId, requestId, baseReq, probe = std::move(probe)]() mutable {
            const auto rawDet = ClientAssetDetector::detect(*probe);
            DetectedClientAssets det;
            det.metadataFileName = rawDet.metadata_file_name;
            det.spritesFileName = rawDet.sprites_file_name;
            det.datSignature = rawDet.dat_signature;
            det.sprSignature = rawDet.spr_signature;
            det.transparency = rawDet.transparency;
            det.extended = rawDet.extended;
            det.frameDurations = rawDet.frame_durations;
            det.frameGroups = rawDet.frame_groups;
            det.warnings = rawDet.warnings;

            if (!wxTheApp) {
                return;
            }
            wxTheApp->CallAfter([this, alive, draftId, requestId, baseReq, det = std::move(det)]() mutable {
                if (!alive || !alive->load()) {
                    return;
                }
                auto& self = *this;
                if (self.m_activeDetectionRequestId != requestId || !self.m_currentDraft || self.m_currentDraft->draftId != draftId) {
                    return;
                }
                self.m_pendingDetection = false;

                baseReq.detected = std::move(det);
                const auto res = ResolveClientAssets(baseReq);
                const std::string fallbackMeta = self.m_currentDraft->isProtobuf() ? "appearances.dat" : "Tibia.dat";
                const std::string fallbackSpr = self.m_currentDraft->isProtobuf() ? "catalog-content.json" : "Tibia.spr";

                self.m_updatingForm = true;
                if (!res.resolvedClientPath.empty()) {
                    self.m_clientPathRow->SetPath(Utf8ToWx(res.resolvedClientPath));
                    self.m_currentDraft->clientPath = res.resolvedClientPath;
                    self.m_currentDraft->fieldStates["clientPath"] = FieldVisualState::UnsavedPulsing;
                }
                if (!self.m_currentDraft->dataDirUserOverwritten && !res.resolvedDataDir.empty()) {
                    self.m_dataDirRow->SetPath(Utf8ToWx(res.resolvedDataDir));
                    self.m_currentDraft->fieldStates["dataDirectory"] = FieldVisualState::UnsavedPulsing;
                }
                if (!res.resolvedMetadataFile.empty()) {
                    self.m_metadataFileRow->SetPath(Utf8ToWx(res.resolvedMetadataFile));
                    self.m_currentDraft->metadataFile
                        = SanitizeAssetRelativePath(res.resolvedMetadataFile, res.resolvedClientPath, fallbackMeta);
                    self.m_currentDraft->fieldStates["metadataFile"] = FieldVisualState::UnsavedPulsing;
                }
                if (!res.resolvedSpritesFile.empty()) {
                    self.m_spritesFileRow->SetPath(Utf8ToWx(res.resolvedSpritesFile));
                    self.m_currentDraft->spritesFile
                        = SanitizeAssetRelativePath(res.resolvedSpritesFile, res.resolvedClientPath, fallbackSpr);
                    self.m_currentDraft->fieldStates["spritesFile"] = FieldVisualState::UnsavedPulsing;
                }
                if (!self.m_currentDraft->itemsDbUserOverwritten) {
                    self.m_itemsDbRow->SetPath(Utf8ToWx(res.resolvedItemsDb));
                    self.m_autoItemsDbFromClientPath = res.itemsDbFromClientPath;
                    self.m_currentDraft->itemsDbPath = res.itemsDbFromClientPath ? res.resolvedItemsDb : std::string();
                    if (!res.resolvedItemsDb.empty()) {
                        self.m_currentDraft->fieldStates["itemsDb"] = FieldVisualState::UnsavedPulsing;
                    }
                }

                if (res.datSignature) {
                    self.m_currentDraft->datSignature = *res.datSignature;
                    self.m_datSigEdit->ChangeValue(Utf8ToWx(FormatHex8(*res.datSignature)));
                    self.m_currentDraft->fieldStates["datSig"] = FieldVisualState::UnsavedPulsing;
                }
                if (res.sprSignature) {
                    self.m_currentDraft->sprSignature = *res.sprSignature;
                    self.m_sprSigEdit->ChangeValue(Utf8ToWx(FormatHex8(*res.sprSignature)));
                    self.m_currentDraft->fieldStates["sprSig"] = FieldVisualState::UnsavedPulsing;
                }
                if (res.transparency) {
                    self.m_currentDraft->transparency = *res.transparency;
                    self.m_transparencyChk->SetValue(*res.transparency);
                    self.m_currentDraft->fieldStates["transparency"] = FieldVisualState::UnsavedPulsing;
                }
                if (res.extended) {
                    self.m_currentDraft->extended = *res.extended;
                    self.m_extendedChk->SetValue(*res.extended);
                    self.m_currentDraft->fieldStates["extended"] = FieldVisualState::UnsavedPulsing;
                }
                if (res.frameDurations) {
                    self.m_currentDraft->frameDurations = *res.frameDurations;
                    self.m_frameDurationsChk->SetValue(*res.frameDurations);
                    self.m_currentDraft->fieldStates["frameDurations"] = FieldVisualState::UnsavedPulsing;
                }
                if (res.frameGroups) {
                    self.m_currentDraft->frameGroups = *res.frameGroups;
                    self.m_frameGroupsChk->SetValue(*res.frameGroups);
                    self.m_currentDraft->fieldStates["frameGroups"] = FieldVisualState::UnsavedPulsing;
                }

                self.m_currentDraft->dirty = true;
                self.m_updatingForm = false;
                if (res.isError) {
                    self.m_currentDraft->fieldStates["clientPath"] = FieldVisualState::GuidedPulsing;
                }
                self.SyncHighlightsFromDraft();
                if (res.isError) {
                    self.m_highlight->SetState(self.m_clientPathRow->BrowseButton(), FieldVisualState::GuidedPulsing);
                }

                if (self.m_onDraftMutated) {
                    self.m_onDraftMutated();
                }
                if (self.m_onStatus) {
                    self.m_onStatus(Utf8ToWx(res.statusMessage), res.isError ? StatusSeverity::Error : StatusSeverity::Warning);
                }
            });
        }).detach();
    }

    void ClientDetailPanel::DetachDraft()
    {
        InvalidatePendingDetection();
        m_autoItemsDbFromClientPath = false;
        m_currentDraft = nullptr;
    }

    void ClientDetailPanel::LoadFromDraft(ClientConfigDraft* draft)
    {
        InvalidatePendingDetection();
        m_autoItemsDbFromClientPath = false;
        if (!draft) {
            ClearForm();
            return;
        }

        m_updatingForm = true;
        m_currentDraft = draft;
        m_highlight->ClearAll();
        Enable(true);
        SetExtendedSectionsVisible(true);

        const DataSourceKind kind = ToDataSourceKind(draft->definitionMode);
        m_sourceSeg->SetCurrentIndex(static_cast<int>(kind), false);
        UpdateDataSourceControls(kind);

        PopulateVersionCombo(kind, false);
        int vIdx = wxNOT_FOUND;
        if (!draft->baseTemplate.empty()) {
            for (size_t i = 0; i < m_versionEntries.size(); ++i) {
                if (!m_versionEntries[i].isCustomAction && !m_versionEntries[i].isPlaceholder
                    && m_versionEntries[i].templateName == draft->baseTemplate) {
                    vIdx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (vIdx == wxNOT_FOUND) {
            for (size_t i = 0; i < m_versionEntries.size(); ++i) {
                if (!m_versionEntries[i].isCustomAction && !m_versionEntries[i].isPlaceholder
                    && m_versionEntries[i].version == draft->version) {
                    vIdx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (vIdx == wxNOT_FOUND && draft->version > 0) {
            const int insertPos = std::max(0, static_cast<int>(m_versionEntries.size()) - 1);
            m_versionChoice->Insert(wxstr(std::to_string(draft->version)), insertPos);
            m_versionEntries.insert(m_versionEntries.begin() + insertPos, VersionComboEntry {.version = draft->version});
            vIdx = insertPos;
        }
        if (vIdx != wxNOT_FOUND) {
            m_versionChoice->SetSelection(vIdx);
        }
        m_lastNonCustomVersionSelection = vIdx;

        UpdateParserBadge(draft->version, draft->isProtobuf());
        m_nameEdit->ChangeValue(Utf8ToWx(draft->name));
        m_descEdit->ChangeValue(Utf8ToWx(draft->description));

        ClientAssetResolveRequest req;
        req.rawClientPath = draft->clientPath;
        req.rawDataDir = draft->dataDirUserOverwritten ? draft->dataDirectory : std::string();
        req.fallbackDataDir = draft->dataDirectory;
        req.fallbackMetadataFile = draft->metadataFile;
        req.fallbackSpritesFile = draft->spritesFile;
        req.clientVersion = draft->version;
        req.dataSource = kind;
        req.preserveProtobufOtb = (draft->definitionMode == ItemDefinitionMode::ProtobufOtb);
        req.appDir = WxPathToFs(FileSystem::GetExecDirectory());
        req.dataRootDir = WxPathToFs(FileSystem::GetDataDirectory());
        const auto res = ResolveClientAssets(req);

        m_clientPathRow->SetPath(Utf8ToWx(
            draft->clientPath.empty() ? std::string() : (!res.resolvedClientPath.empty() ? res.resolvedClientPath : draft->clientPath)
        ));
        m_dataDirRow->SetPath(Utf8ToWx(!res.resolvedDataDir.empty() ? res.resolvedDataDir : draft->dataDirectory));
        m_metadataFileRow->SetPath(Utf8ToWx(!res.resolvedMetadataFile.empty() ? res.resolvedMetadataFile : draft->metadataFile));
        m_spritesFileRow->SetPath(Utf8ToWx(!res.resolvedSpritesFile.empty() ? res.resolvedSpritesFile : draft->spritesFile));
        if (!draft->itemsDbPath.empty()) {
            m_itemsDbRow->SetPath(Utf8ToWx(draft->itemsDbPath));
            m_autoItemsDbFromClientPath = IsAutoItemsDbFromClientPath(*draft, res);
        } else {
            m_itemsDbRow->SetPath(Utf8ToWx(res.resolvedItemsDb));
            m_autoItemsDbFromClientPath = res.itemsDbFromClientPath;
        }

        m_otbIdEdit->ChangeValue(wxstr(std::to_string(draft->otbId)));
        m_otbMajorEdit->ChangeValue(wxstr(std::to_string(draft->otbMajor)));
        m_otbmEdit->ChangeValue(Utf8ToWx(FormatOtbmVersions(draft->otbmVersions)));
        m_datSigEdit->ChangeValue(Utf8ToWx(FormatHex8(draft->datSignature)));
        m_sprSigEdit->ChangeValue(Utf8ToWx(FormatHex8(draft->sprSignature)));

        m_transparencyChk->SetValue(draft->transparency);
        m_extendedChk->SetValue(draft->extended);
        m_frameDurationsChk->SetValue(draft->frameDurations);
        m_frameGroupsChk->SetValue(draft->frameGroups);
        m_setDefaultChk->SetValue(draft->isDefault);

        m_updatingForm = false;
        SyncHighlightsFromDraft();

        if (m_onStatus) {
            if (draft->dirty) {
                m_onStatus(wxstr(std::format("Status: {} | Modified (unsaved)", draft->version)), StatusSeverity::Warning);
            } else {
                m_onStatus(wxstr(std::format("Status: {} | Saved", draft->version)), StatusSeverity::Success);
            }
        }
    }

    void ClientDetailPanel::PrepareForNewClient(ClientConfigDraft* draft)
    {
        InvalidatePendingDetection();
        m_autoItemsDbFromClientPath = false;
        if (!draft) {
            ClearForm();
            return;
        }

        m_updatingForm = true;
        m_currentDraft = draft;
        m_highlight->ClearAll();
        Enable(true);

        const DataSourceKind kind = ToDataSourceKind(draft->definitionMode);
        m_sourceSeg->SetCurrentIndex(static_cast<int>(kind), false);
        UpdateDataSourceControls(kind);
        PopulateVersionCombo(kind, true);
        const int initSel = FindVersionSelectionForDraft(*draft);
        m_versionChoice->SetSelection(initSel);
        m_lastNonCustomVersionSelection = initSel;

        UpdateParserBadge(draft->version, draft->isProtobuf());
        m_nameEdit->ChangeValue(Utf8ToWx(draft->name));
        m_descEdit->ChangeValue(Utf8ToWx(draft->description));

        m_clientPathRow->SetPath(Utf8ToWx(draft->clientPath));
        m_dataDirRow->SetPath(Utf8ToWx(draft->dataDirectory));
        m_metadataFileRow->SetPath(Utf8ToWx(draft->metadataFile));
        m_spritesFileRow->SetPath(Utf8ToWx(draft->spritesFile));
        m_itemsDbRow->SetPath(Utf8ToWx(draft->itemsDbPath));
        m_otbIdEdit->ChangeValue(draft->otbId > 0 ? wxstr(std::to_string(draft->otbId)) : wxString());
        m_otbMajorEdit->ChangeValue(draft->otbMajor > 0 ? wxstr(std::to_string(draft->otbMajor)) : wxString());
        m_otbmEdit->ChangeValue(Utf8ToWx(FormatOtbmVersions(draft->otbmVersions)));
        m_datSigEdit->ChangeValue(draft->datSignature > 0 ? Utf8ToWx(FormatHex8(draft->datSignature)) : wxString());
        m_sprSigEdit->ChangeValue(draft->sprSignature > 0 ? Utf8ToWx(FormatHex8(draft->sprSignature)) : wxString());

        m_transparencyChk->SetValue(draft->transparency);
        m_extendedChk->SetValue(draft->extended);
        m_frameDurationsChk->SetValue(draft->frameDurations);
        m_frameGroupsChk->SetValue(draft->frameGroups);
        m_setDefaultChk->SetValue(draft->isDefault);

        SetExtendedSectionsVisible(draft->version > 0);
        if (draft->version == 0) {
            draft->fieldStates["version"] = FieldVisualState::GuidedPulsing;
        }
        m_updatingForm = false;

        SyncHighlightsFromDraft();
        if (draft->version == 0 && m_onStatus) {
            m_onStatus("Step 1: Select Client Version to continue", StatusSeverity::Warning);
        }
    }

    void ClientDetailPanel::CommitUiToDraft()
    {
        if (!m_currentDraft) {
            return;
        }
        const auto kind = static_cast<DataSourceKind>(std::clamp(m_sourceSeg->GetCurrentIndex(), 0, 3));
        const bool preserveProtoOtb = (m_currentDraft->definitionMode == ItemDefinitionMode::ProtobufOtb);
        m_currentDraft->definitionMode = ToItemDefinitionMode(kind, preserveProtoOtb);

        const int sel = m_versionChoice->GetSelection();
        if (sel >= 0 && sel < static_cast<int>(m_versionEntries.size())) {
            const auto& entry = m_versionEntries[sel];
            if (!entry.isPlaceholder && !entry.isCustomAction) {
                m_currentDraft->version = entry.version;
            }
        }

        m_currentDraft->name = nstr(m_nameEdit->GetValue().Trim(true).Trim(false));
        m_currentDraft->description = nstr(m_descEdit->GetValue());
        m_currentDraft->clientPath = nstr(m_clientPathRow->GetPath().Trim(true).Trim(false));

        const std::string dataDirText = nstr(m_dataDirRow->GetPath().Trim(true).Trim(false));
        m_currentDraft->dataDirectory = NormalizeDataDirForStorage(
            dataDirText, WxPathToFs(FileSystem::GetDataDirectory()), WxPathToFs(FileSystem::GetExecDirectory())
        );

        const std::string defaultMeta = m_currentDraft->isProtobuf() ? "appearances.dat" : "Tibia.dat";
        const std::string defaultSpr = m_currentDraft->isProtobuf() ? "catalog-content.json" : "Tibia.spr";
        m_currentDraft->metadataFile
            = SanitizeAssetRelativePath(nstr(m_metadataFileRow->GetPath()), m_currentDraft->clientPath, defaultMeta);
        m_currentDraft->spritesFile = SanitizeAssetRelativePath(nstr(m_spritesFileRow->GetPath()), m_currentDraft->clientPath, defaultSpr);
        m_currentDraft->itemsDbPath = ResolveCommittedItemsDbPath(
            nstr(m_itemsDbRow->GetPath()), m_currentDraft->itemsDbUserOverwritten, m_autoItemsDbFromClientPath, m_pendingDetection,
            m_currentDraft->clientPath
        );

        m_currentDraft->otbId = ParseUInt(m_otbIdEdit->GetValue());
        m_currentDraft->otbMajor = ParseUInt(m_otbMajorEdit->GetValue());
        m_currentDraft->otbmVersions = ParseOtbmVersions(nstr(m_otbmEdit->GetValue()));

        if (m_currentDraft->isProtobuf()) {
            m_currentDraft->datSignature = 0;
            m_currentDraft->sprSignature = 0;
        } else {
            m_currentDraft->datSignature = ParseHex32(nstr(m_datSigEdit->GetValue())).value_or(0u);
            m_currentDraft->sprSignature = ParseHex32(nstr(m_sprSigEdit->GetValue())).value_or(0u);
        }

        m_currentDraft->transparency = m_transparencyChk->GetValue();
        m_currentDraft->extended = m_extendedChk->GetValue();
        m_currentDraft->frameDurations = m_frameDurationsChk->GetValue();
        m_currentDraft->frameGroups = m_frameGroupsChk->GetValue();
        m_currentDraft->isDefault = m_setDefaultChk->GetValue();
    }

    void ClientDetailPanel::ClearForm()
    {
        InvalidatePendingDetection();
        m_autoItemsDbFromClientPath = false;
        m_lastNonCustomVersionSelection = wxNOT_FOUND;
        m_updatingForm = true;
        m_currentDraft = nullptr;
        m_highlight->ClearAll();

        PopulateVersionCombo(DataSourceKind::Otb, false);
        UpdateParserBadge(0, false);
        m_nameEdit->ChangeValue(wxEmptyString);
        m_descEdit->ChangeValue(wxEmptyString);
        m_clientPathRow->Clear();
        m_dataDirRow->Clear();
        m_metadataFileRow->Clear();
        m_spritesFileRow->Clear();
        m_itemsDbRow->Clear();
        m_otbIdEdit->ChangeValue(wxEmptyString);
        m_otbMajorEdit->ChangeValue(wxEmptyString);
        m_otbmEdit->ChangeValue(wxEmptyString);
        m_datSigEdit->ChangeValue(wxEmptyString);
        m_sprSigEdit->ChangeValue(wxEmptyString);
        m_transparencyChk->SetValue(false);
        m_extendedChk->SetValue(false);
        m_frameDurationsChk->SetValue(false);
        m_frameGroupsChk->SetValue(false);
        m_setDefaultChk->SetValue(false);
        m_sourceSeg->SetCurrentIndex(0, false);

        SetExtendedSectionsVisible(true);
        Enable(false);
        m_updatingForm = false;

        if (m_onStatus) {
            m_onStatus("No clients configured. Click '+' to add one.", StatusSeverity::Success);
        }
    }

    void ClientDetailPanel::MarkSaved()
    {
        m_highlight->MarkSaved();
        if (m_currentDraft) {
            for (auto& st : m_currentDraft->fieldStates | std::views::values) {
                if (st == FieldVisualState::UnsavedPulsing || st == FieldVisualState::GuidedPulsing) {
                    st = FieldVisualState::SavedGreen;
                }
            }
            if (m_onStatus) {
                m_onStatus(wxstr(std::format("Status: {} | Saved", m_currentDraft->version)), StatusSeverity::Success);
            }
        }
    }

    void ClientDetailPanel::SyncDefaultFromTable(bool isDefault)
    {
        m_updatingForm = true;
        if (m_setDefaultChk) {
            m_setDefaultChk->SetValue(isDefault);
        }
        if (m_currentDraft) {
            m_currentDraft->isDefault = isDefault;
        }
        m_updatingForm = false;
    }

    void ClientDetailPanel::SetExtendedSectionsVisible(bool visible)
    {
        Freeze();
        if (m_filesSec) {
            m_filesSec->Show(visible);
            if (GetSizer()) {
                GetSizer()->Show(m_filesSec->Sizer(), visible, true);
            }
        }
        if (m_pairRowSizer) {
            if (m_compatSec) {
                m_compatSec->Show(visible);
            }
            if (m_sigsSec) {
                m_sigsSec->Show(visible);
            }
            if (GetSizer()) {
                GetSizer()->Show(m_pairRowSizer, visible, true);
            }
        }
        if (m_featsSec) {
            m_featsSec->Show(visible);
            if (GetSizer()) {
                GetSizer()->Show(m_featsSec->Sizer(), visible, true);
            }
        }
        if (m_defaultSec) {
            m_defaultSec->Show(visible);
            if (GetSizer()) {
                GetSizer()->Show(m_defaultSec->Sizer(), visible, true);
            }
        }
        if (visible && m_currentDraft) {
            UpdateDataSourceControls(ToDataSourceKind(m_currentDraft->definitionMode));
        } else {
            Layout();
            FitInside();
        }
        Thaw();
    }

    void ClientDetailPanel::MarkFieldEdited(wxWindow* widget, std::string_view key)
    {
        if (m_updatingForm || !m_currentDraft) {
            return;
        }
        m_currentDraft->dirty = true;
        m_currentDraft->fieldStates[std::string(key)] = FieldVisualState::UnsavedPulsing;
        m_highlight->SetState(widget, FieldVisualState::UnsavedPulsing);
        if (m_onStatus) {
            m_onStatus(wxstr(std::format("Status: {} | Modified (unsaved)", m_currentDraft->version)), StatusSeverity::Warning);
        }
        if (m_onDraftMutated) {
            m_onDraftMutated();
        }
    }

    void ClientDetailPanel::SyncHighlightsFromDraft()
    {
        if (!m_currentDraft) {
            return;
        }
        const auto applyState = [&](std::string_view key, wxWindow* w) {
            const auto it = m_currentDraft->fieldStates.find(std::string(key));
            const auto st = (it != m_currentDraft->fieldStates.end()) ? it->second : FieldVisualState::None;
            m_highlight->SetState(w, st);
        };
        applyState("dataSource", m_sourceSeg);
        applyState("version", m_versionHighlightFrame);
        applyState("name", m_nameEdit);
        applyState("description", m_descEdit);
        applyState("clientPath", m_clientPathRow->TextCtrl());
        applyState("dataDirectory", m_dataDirRow->TextCtrl());
        applyState("metadataFile", m_metadataFileRow->TextCtrl());
        applyState("spritesFile", m_spritesFileRow->TextCtrl());
        applyState("itemsDb", m_itemsDbRow->TextCtrl());
        applyState("otbId", m_otbIdEdit);
        applyState("otbMajor", m_otbMajorEdit);
        applyState("otbm", m_otbmEdit);
        applyState("datSig", m_datSigEdit);
        applyState("sprSig", m_sprSigEdit);
        applyState("transparency", m_transparencyChk);
        applyState("extended", m_extendedChk);
        applyState("frameDurations", m_frameDurationsChk);
        applyState("frameGroups", m_frameGroupsChk);
        applyState("setDefault", m_setDefaultChk);
    }

    void ClientDetailPanel::RefreshTheme()
    {
        const wxColour surf = Theme::Get(Theme::Role::Surface);
        SetBackgroundColour(surf);
        for (auto* sec :
             {m_identitySec.get(), m_filesSec.get(), m_compatSec.get(), m_sigsSec.get(), m_featsSec.get(), m_defaultSec.get()}) {
            if (sec) {
                sec->RefreshTheme();
            }
        }
        if (m_sourceSeg) {
            m_sourceSeg->RefreshTheme();
        }
        if (m_versionHighlightFrame) {
            m_versionHighlightFrame->SetBackgroundColour(
                m_versionHighlightFrame->GetParent() ? m_versionHighlightFrame->GetParent()->GetBackgroundColour() : surf
            );
            m_versionHighlightFrame->Refresh();
        }
        if (m_versionChoice) {
            m_versionChoice->SetBackgroundColour(Theme::Get(Theme::Role::Background));
            m_versionChoice->SetForegroundColour(Theme::Get(Theme::Role::Text));
            m_versionChoice->Refresh();
        }
        for (auto* picker : {m_clientPathRow, m_dataDirRow, m_metadataFileRow, m_spritesFileRow, m_itemsDbRow}) {
            if (picker) {
                picker->RefreshTheme();
            }
        }
        for (auto* chk : {m_transparencyChk, m_extendedChk, m_frameDurationsChk, m_frameGroupsChk, m_setDefaultChk}) {
            if (chk) {
                chk->SetForegroundColour(Theme::Get(Theme::Role::Text));
                chk->SetBackgroundColour(chk->GetParent()->GetBackgroundColour());
            }
        }
        if (m_currentDraft) {
            UpdateParserBadge(m_currentDraft->version, m_currentDraft->isProtobuf());
        }
        m_highlight->RefreshTheme();
        Refresh();
    }

} // namespace rme::ui::dialogs
