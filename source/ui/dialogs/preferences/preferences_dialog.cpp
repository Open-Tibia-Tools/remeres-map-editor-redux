// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_dialog.h"

#include <algorithm>
#include <format>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/notebook.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>
#include <wx/vector.h>

#include "app/main.h"
#include "app/settings.h"
#include "map/position_format.h"
#include "rendering/core/floor_visibility_mode.h"
#include "rendering/core/hardware_profile.h"
#include "ui/controls/color_swatch_button.h"
#include "ui/controls/path_picker_row.h"
#include "ui/controls/section_box.h"
#include "ui/controls/themed_button.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"
#include "ui/managers/vsync_policy.h"
#include "ui/theme.h"
#include "util/common.h"
#include "util/image_manager.h"

namespace rme::ui::dialogs {

    namespace {

        using namespace rme::app::preferences;
        using namespace rme::ui::controls;

        struct OverlayKeyTuple {
            const char* label;
            Config::Key r;
            Config::Key g;
            Config::Key b;
            Config::Key a;
            Config::Key mode;
            RgbaBlendDefault OverlayDefaultsTable::* member;
        };

        constexpr std::array<OverlayKeyTuple, 9> kOverlayMappings {{
            {"Zone Border:", Config::ZONE_BORDER_COLOR_R, Config::ZONE_BORDER_COLOR_G, Config::ZONE_BORDER_COLOR_B,
             Config::ZONE_BORDER_COLOR_A, Config::ZONE_BORDER_BLEND_MODE, &OverlayDefaultsTable::zoneBorder},
            {"Protection Zone:", Config::ZONE_PZ_COLOR_R, Config::ZONE_PZ_COLOR_G, Config::ZONE_PZ_COLOR_B, Config::ZONE_PZ_COLOR_A,
             Config::ZONE_PZ_BLEND_MODE, &OverlayDefaultsTable::zonePz},
            {"Non-PvP Zone:", Config::ZONE_NOPVP_COLOR_R, Config::ZONE_NOPVP_COLOR_G, Config::ZONE_NOPVP_COLOR_B,
             Config::ZONE_NOPVP_COLOR_A, Config::ZONE_NOPVP_BLEND_MODE, &OverlayDefaultsTable::zoneNoPvp},
            {"No-Logout Zone:", Config::ZONE_NOLOGOUT_COLOR_R, Config::ZONE_NOLOGOUT_COLOR_G, Config::ZONE_NOLOGOUT_COLOR_B,
             Config::ZONE_NOLOGOUT_COLOR_A, Config::ZONE_NOLOGOUT_BLEND_MODE, &OverlayDefaultsTable::zoneNoLogout},
            {"PvP Zone:", Config::ZONE_PVP_COLOR_R, Config::ZONE_PVP_COLOR_G, Config::ZONE_PVP_COLOR_B, Config::ZONE_PVP_COLOR_A,
             Config::ZONE_PVP_BLEND_MODE, &OverlayDefaultsTable::zonePvp},
            {"Blocking / Pathing:", Config::ZONE_BLOCKING_COLOR_R, Config::ZONE_BLOCKING_COLOR_G, Config::ZONE_BLOCKING_COLOR_B,
             Config::ZONE_BLOCKING_COLOR_A, Config::ZONE_BLOCKING_BLEND_MODE, &OverlayDefaultsTable::zoneBlocking},
            {"Spawn Radius:", Config::ZONE_SPAWN_COLOR_R, Config::ZONE_SPAWN_COLOR_G, Config::ZONE_SPAWN_COLOR_B,
             Config::ZONE_SPAWN_COLOR_A, Config::ZONE_SPAWN_BLEND_MODE, &OverlayDefaultsTable::zoneSpawn},
            {"Selected House:", Config::HOUSE_ACTIVE_COLOR_R, Config::HOUSE_ACTIVE_COLOR_G, Config::HOUSE_ACTIVE_COLOR_B,
             Config::HOUSE_ACTIVE_COLOR_A, Config::HOUSE_ACTIVE_BLEND_MODE, &OverlayDefaultsTable::houseActive},
            {"Other Houses:", Config::HOUSE_INACTIVE_COLOR_R, Config::HOUSE_INACTIVE_COLOR_G, Config::HOUSE_INACTIVE_COLOR_B,
             Config::HOUSE_INACTIVE_COLOR_A, Config::HOUSE_INACTIVE_BLEND_MODE, &OverlayDefaultsTable::houseInactive},
        }};

        struct IconDensityEntry {
            const char* label;
            Config::Key key;
            bool PreferenceDraft::* member;
        };

        constexpr std::array<IconDensityEntry, 8> kIconDensityMappings {{
            {"Large terrain tool and size icons", Config::USE_LARGE_TERRAIN_TOOLBAR, &PreferenceDraft::largeTerrainToolbar},
            {"Large collections tool and size icons", Config::USE_LARGE_COLLECTION_TOOLBAR, &PreferenceDraft::largeCollectionToolbar},
            {"Large doodad palette icons", Config::USE_LARGE_DOODAD_SIZEBAR, &PreferenceDraft::largeDoodadSizebar},
            {"Large item palette icons", Config::USE_LARGE_ITEM_SIZEBAR, &PreferenceDraft::largeItemSizebar},
            {"Large house palette icons", Config::USE_LARGE_HOUSE_SIZEBAR, &PreferenceDraft::largeHouseSizebar},
            {"Large RAW palette icons", Config::USE_LARGE_RAW_SIZEBAR, &PreferenceDraft::largeRawSizebar},
            {"Large container view icons", Config::USE_LARGE_CONTAINER_ICONS, &PreferenceDraft::largeContainerIcons},
            {"Large item picker icons", Config::USE_LARGE_CHOOSE_ITEM_ICONS, &PreferenceDraft::largeChooseItemIcons},
        }};

        RgbaBlendDefault ReadRgbaFromSettings(Config::Key r, Config::Key g, Config::Key b, Config::Key a, Config::Key mode)
        {
            return RgbaBlendDefault {
                .r = static_cast<uint8_t>(std::clamp(g_settings.getInteger(r), 0, 255)),
                .g = static_cast<uint8_t>(std::clamp(g_settings.getInteger(g), 0, 255)),
                .b = static_cast<uint8_t>(std::clamp(g_settings.getInteger(b), 0, 255)),
                .a = static_cast<uint8_t>(std::clamp(g_settings.getInteger(a), 0, 255)),
                .blendMode = std::clamp(g_settings.getInteger(mode), 0, 1),
            };
        }

        void WriteRgbaToSettings(const RgbaBlendDefault& val, Config::Key r, Config::Key g, Config::Key b, Config::Key a, Config::Key mode)
        {
            g_settings.setInteger(r, val.r);
            g_settings.setInteger(g, val.g);
            g_settings.setInteger(b, val.b);
            g_settings.setInteger(a, val.a);
            g_settings.setInteger(mode, std::clamp(val.blendMode, 0, 1));
        }

        wxCheckBox* AddCheckBoxRow(SectionBox* sec, const wxString& label, const wxString& tip = wxEmptyString)
        {
            auto* chk = new wxCheckBox(sec->Host(), wxID_ANY, wxEmptyString);
            chk->SetLabelText(label);
            chk->SetMinSize(wxSize(-1, sec->Host()->FromDIP(22)));
            chk->SetForegroundColour(Theme::Get(Theme::Role::Text));
            chk->SetBackgroundColour(sec->Host()->GetBackgroundColour());
            if (!tip.IsEmpty()) {
                chk->SetToolTip(tip);
            }
            sec->AddFullRow(chk, 3);
            return chk;
        }

        wxChoice* MakeChoice(wxWindow* parent)
        {
            auto* choice = new wxChoice(parent, wxID_ANY);
            choice->SetMinSize(wxSize(-1, parent->FromDIP(28)));
            choice->SetBackgroundColour(Theme::Get(Theme::Role::Background));
            choice->SetForegroundColour(Theme::Get(Theme::Role::Text));
            return choice;
        }

        wxSpinCtrl* MakeSpin(wxWindow* host, int minV, int maxV, int widthDip = 130)
        {
            auto* sp = new wxSpinCtrl(
                host, wxID_ANY, wxEmptyString, wxDefaultPosition, host->FromDIP(wxSize(widthDip, 28)), wxSP_ARROW_KEYS, minV, maxV
            );
            sp->SetMinSize(host->FromDIP(wxSize(widthDip, 28)));
            sp->SetBackgroundColour(Theme::Get(Theme::Role::Background));
            sp->SetForegroundColour(Theme::Get(Theme::Role::Text));
            return sp;
        }

        wxScrolledWindow* MakeScrollableTab(wxWindow* parent, std::vector<wxScrolledWindow*>& registry)
        {
            auto* scroll = new wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
            scroll->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
            scroll->SetScrollRate(0, parent->FromDIP(18));
            scroll->Bind(wxEVT_SIZE, [scroll](wxSizeEvent& e) {
                e.Skip();
                scroll->FitInside();
            });
            registry.push_back(scroll);
            return scroll;
        }

        constexpr int kPrefLabelWidthDip = 160;

    } // namespace

    PreferencesDialog::PreferencesDialog(wxWindow* parent) :
        wxDialog(
            parent, wxID_ANY, "Preferences", wxDefaultPosition, parent ? parent->FromDIP(wxSize(860, 640)) : wxSize(860, 640),
            wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER
        )
    {
        SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        SetForegroundColour(Theme::Get(Theme::Role::Text));
        SetMinSize(FromDIP(wxSize(760, 540)));

        wxIcon icon;
        icon.CopyFromBitmap(IMAGE_MANAGER.GetBitmap(ICON_GEAR, FromDIP(wxSize(32, 32))));
        SetIcon(icon);

        BuildUi();
        LoadFromSettings();
        CentreOnParent();
    }

    PreferencesDialog::~PreferencesDialog() = default;

    void PreferencesDialog::BuildUi()
    {
        auto* root = new wxBoxSizer(wxVERTICAL);

        m_tabs = new wxNotebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxNB_TOP);
        m_tabs->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        m_tabs->SetForegroundColour(Theme::Get(Theme::Role::Text));
        RebuildTabIcons();

        m_tabs->AddPage(CreateGeneralTab(m_tabs), "General", true, 0);
        m_tabs->AddPage(CreateEditorTab(m_tabs), "Editor", false, 1);
        m_tabs->AddPage(CreateGraphicsTab(m_tabs), "Graphics", false, 2);
        m_tabs->AddPage(CreateInterfaceTab(m_tabs), "Interface", false, 3);
        m_tabs->AddPage(CreateCompatibilityTab(m_tabs), "Compatibility", false, 4);

        root->Add(m_tabs, wxSizerFlags(1).Expand().Border(wxALL, Theme::Grid(3)));

        // Footer
        const wxColour textCol = Theme::Get(Theme::Role::Text);
        const wxColour onAccentCol = Theme::Get(Theme::Role::TextOnAccent);
        auto* footer = new wxBoxSizer(wxHORIZONTAL);

        m_defaultsBtn = new wxButton(this, wxID_ANY, "Restore Defaults");
        m_defaultsBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_defaultsBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_UNDO, textCol));
        m_defaultsBtn->SetToolTip("Reset all preferences across all tabs to their factory defaults");
        ApplyThemeButtonStyle(m_defaultsBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_defaultsBtn, wxSizerFlags().CenterVertical());

        footer->AddStretchSpacer();

        m_cancelBtn = new wxButton(this, wxID_CANCEL, "Cancel");
        m_cancelBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_cancelBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK, textCol));
        ApplyThemeButtonStyle(m_cancelBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_cancelBtn, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

        m_applyBtn = new wxButton(this, wxID_APPLY, "Apply");
        m_applyBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_applyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SYNC, textCol));
        m_applyBtn->SetToolTip("Apply and save changes immediately without closing");
        ApplyThemeButtonStyle(m_applyBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_applyBtn, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

        m_saveBtn = new wxButton(this, wxID_OK, "Save Preferences");
        m_saveBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_saveBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_CHECK, onAccentCol));
        m_saveBtn->SetDefault();
        ApplyThemeButtonStyle(m_saveBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        footer->Add(m_saveBtn, wxSizerFlags().CenterVertical());

        root->Add(footer, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));
        SetSizer(root);

        m_defaultsBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRestoreDefaults(); });
        m_applyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SaveSettings(); });
        m_saveBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (!SaveSettings()) {
                return;
            }
            if (IsModal()) {
                EndModal(wxID_OK);
            } else {
                Destroy();
            }
        });
        m_cancelBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (IsModal()) {
                EndModal(wxID_CANCEL);
            } else {
                Destroy();
            }
        });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
            if (IsModal()) {
                EndModal(wxID_CANCEL);
            } else {
                Destroy();
            }
        });
    }

    wxWindow* PreferencesDialog::CreateGeneralTab(wxWindow* parent)
    {
        auto* scroll = MakeScrollableTab(parent, m_scrollPages);
        auto* layout = new wxBoxSizer(wxVERTICAL);

        auto addSection = [&](const wxString& title) -> SectionBox* {
            m_sections.push_back(std::make_unique<SectionBox>(scroll, title, kPrefLabelWidthDip));
            return m_sections.back().get();
        };

        auto* startupSec = addSection("Startup");
        m_welcomeDialogChk = AddCheckBoxRow(startupSec, "Show welcome dialog on startup");
        m_useUpdaterChk = AddCheckBoxRow(startupSec, "Check for updates on startup");
        m_onlyOneInstanceChk = AddCheckBoxRow(startupSec, "Open maps in the same instance");
        layout->Add(startupSec->Sizer(), wxSizerFlags().Expand().Border(wxALL, Theme::Grid(3)));

        auto* safetySec = addSection("Map Safety & Verification");
        m_alwaysMakeBackupChk = AddCheckBoxRow(safetySec, "Always create timestamped map backups on save");
        m_enableTilesetEditChk = AddCheckBoxRow(safetySec, "Enable tileset editing tools");
        m_showLoadWarningsChk = AddCheckBoxRow(safetySec, "Show load warnings in a dialog (otherwise write load-warnings.log)");
        m_showMissingItemsWarnChk = AddCheckBoxRow(safetySec, "Show missing items warning on map load");
        layout->Add(safetySec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        auto* perfSec = addSection("Action History & Performance");
        m_undoSizeSpin = MakeSpin(perfSec->Host(), 10, 50000);
        m_undoMemSizeSpin = MakeSpin(perfSec->Host(), 5, 4096);
        m_workerThreadsSpin = MakeSpin(perfSec->Host(), 1, 64);
        m_replaceSizeSpin = MakeSpin(perfSec->Host(), 0, 100000);
        m_searchLimitSpin = MakeSpin(perfSec->Host(), 100, 1000000);
        m_minimapDelaySpin = MakeSpin(perfSec->Host(), 50, 5000);
        perfSec->AddFormRow("Undo Queue Size:", m_undoSizeSpin, false);
        perfSec->AddFormRow("Undo Memory Limit (MB):", m_undoMemSizeSpin, false);
        perfSec->AddFormRow("Worker Threads:", m_workerThreadsSpin, false);
        perfSec->AddFormRow("Replace Count Limit:", m_replaceSizeSpin, false);
        perfSec->AddFormRow("Search Results Limit:", m_searchLimitSpin, false);
        perfSec->AddFormRow("Minimap Update Delay (ms):", m_minimapDelaySpin, false);
        layout->Add(perfSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        auto* clipSec = addSection("Clipboard Coordinates");
        m_copyPosFormatChoice = MakeChoice(clipSec->Host());
        for (const PositionFormatInfo& info : kPositionFormats) {
            m_copyPosFormatChoice->Append(wxString::FromUTF8(info.label));
        }
        clipSec->AddFormRow("Position Format:", m_copyPosFormatChoice, true);

        m_copyPosPreviewLbl = new wxStaticText(clipSec->Host(), wxID_ANY, "");
        m_copyPosPreviewLbl->SetFont(Theme::GetMonospaceFont(9, true));
        m_copyPosPreviewLbl->SetForegroundColour(Theme::Get(Theme::Role::Accent));
        m_copyPosPreviewLbl->SetBackgroundColour(clipSec->Host()->GetBackgroundColour());
        clipSec->AddFormRow("Output Preview:", m_copyPosPreviewLbl, true);
        layout->Add(clipSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        m_copyPosFormatChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { UpdatePositionPreview(); });

        scroll->SetSizer(layout);
        scroll->FitInside();
        return scroll;
    }

    wxWindow* PreferencesDialog::CreateEditorTab(wxWindow* parent)
    {
        auto* scroll = MakeScrollableTab(parent, m_scrollPages);
        auto* layout = new wxBoxSizer(wxVERTICAL);

        auto addSection = [&](const wxString& title) -> SectionBox* {
            m_sections.push_back(std::make_unique<SectionBox>(scroll, title, kPrefLabelWidthDip));
            return m_sections.back().get();
        };

        auto* brushSec = addSection("Brush Placement & Behavior");
        m_autoAssignDoorIdChk = AddCheckBoxRow(brushSec, "Auto-assign unique IDs to house doors");
        m_eraserLeaveUniqueChk = AddCheckBoxRow(brushSec, "Eraser preserves containers and unique items");
        m_doodadEraseLikeChk = AddCheckBoxRow(brushSec, "Doodad brush only erases matching doodads");
        m_houseRemoveItemsChk = AddCheckBoxRow(brushSec, "House brush clears respawnable items");
        m_autoCreateSpawnChk = AddCheckBoxRow(brushSec, "Auto-create spawn zone when placing creatures");
        layout->Add(brushSec->Sizer(), wxSizerFlags().Expand().Border(wxALL, Theme::Grid(3)));

        auto* safetySec = addSection("Placement Safety");
        m_warnDuplicateIdChk = AddCheckBoxRow(safetySec, "Warn when assigning duplicate IDs");
        m_rawLikeSimoneChk = AddCheckBoxRow(safetySec, "Prevent toporder conflicts during RAW item placement");
        layout->Add(safetySec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        auto* histSec = addSection("Selection, Borderize & History Operations");
        m_groupActionsChk = AddCheckBoxRow(histSec, "Group consecutive brush strokes into single undo step");
        m_mergeMoveChk = AddCheckBoxRow(histSec, "Use merge move (preserve destination ground and items)");
        m_mergePasteChk = AddCheckBoxRow(histSec, "Use merge paste (preserve destination ground and items)");
        m_borderizeDragChk = AddCheckBoxRow(histSec, "Borderize tiles automatically when dragging selections (with Automagic)");
        m_borderizePasteChk = AddCheckBoxRow(histSec, "Borderize tiles automatically when pasting selections (with Automagic)");
        m_borderizeDragThreshSpin = MakeSpin(histSec->Host(), 0, 1000000);
        m_borderizePasteThreshSpin = MakeSpin(histSec->Host(), 0, 1000000);
        histSec->AddFormRow("Drag Borderize Limit:", m_borderizeDragThreshSpin, false);
        histSec->AddFormRow("Paste Borderize Limit:", m_borderizePasteThreshSpin, false);
        layout->Add(histSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        scroll->SetSizer(layout);
        scroll->FitInside();
        return scroll;
    }

    PreferencesDialog::RgbaRowControls PreferencesDialog::CreateRgbaRow(SectionBox* section, const wxString& label)
    {
        RgbaRowControls row;
        auto* host = section->Host();
        auto* sizer = new wxBoxSizer(wxHORIZONTAL);

        row.swatch = new ColorSwatchButton(host);
        sizer->Add(row.swatch, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(10)));

        row.opacityLabel = new wxStaticText(host, wxID_ANY, "Opacity:");
        row.opacityLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        row.opacityLabel->SetBackgroundColour(host->GetBackgroundColour());
        sizer->Add(row.opacityLabel, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(4)));

        row.opacitySpin = new wxSpinCtrl(host, wxID_ANY, "50", wxDefaultPosition, FromDIP(wxSize(68, 28)), wxSP_ARROW_KEYS, 0, 100);
        row.opacitySpin->SetMinSize(FromDIP(wxSize(68, 28)));
        row.opacitySpin->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        row.opacitySpin->SetForegroundColour(Theme::Get(Theme::Role::Text));
        sizer->Add(row.opacitySpin, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(3)));

        row.pctLabel = new wxStaticText(host, wxID_ANY, "%");
        row.pctLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        row.pctLabel->SetBackgroundColour(host->GetBackgroundColour());
        sizer->Add(row.pctLabel, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(10)));

        row.modeLabel = new wxStaticText(host, wxID_ANY, "Mode:");
        row.modeLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        row.modeLabel->SetBackgroundColour(host->GetBackgroundColour());
        sizer->Add(row.modeLabel, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(4)));

        row.blendChoice = MakeChoice(host);
        row.blendChoice->Append("Alpha Blend");
        row.blendChoice->Append("Multiplicative");
        row.blendChoice->SetMinSize(FromDIP(wxSize(128, 28)));
        sizer->Add(row.blendChoice, wxSizerFlags().CenterVertical());

        row.opacitySpin->Bind(wxEVT_SPINCTRL, [sw = row.swatch](wxSpinEvent& e) {
            if (sw) {
                sw->SetAlpha(static_cast<uint8_t>(OpacityPercentToAlpha(e.GetInt())));
            }
        });

        section->AddFormSizerRow(label, sizer, false);
        return row;
    }

    void PreferencesDialog::ApplyRgbaToRow(RgbaRowControls& row, const RgbaBlendDefault& val)
    {
        if (row.swatch) {
            row.swatch->SetRgba(val.r, val.g, val.b, val.a);
        }
        const int pct = AlphaToOpacityPercent(val.a);
        row.loadedAlpha = val.a;
        row.loadedPercent = pct;
        if (row.opacitySpin) {
            row.opacitySpin->SetValue(pct);
        }
        if (row.blendChoice) {
            row.blendChoice->SetSelection(std::clamp(val.blendMode, 0, 1));
        }
    }

    RgbaBlendDefault PreferencesDialog::ReadRgbaFromRow(const RgbaRowControls& row) const
    {
        const wxColour rgb = row.swatch ? row.swatch->GetRgb() : wxColour(0, 0, 0);
        uint8_t alpha = row.loadedAlpha;
        if (row.opacitySpin && row.opacitySpin->GetValue() != row.loadedPercent) {
            alpha = static_cast<uint8_t>(OpacityPercentToAlpha(row.opacitySpin->GetValue()));
        }
        const int mode = row.blendChoice ? std::clamp(row.blendChoice->GetSelection(), 0, 1) : 0;
        return RgbaBlendDefault {
            .r = rgb.Red(),
            .g = rgb.Green(),
            .b = rgb.Blue(),
            .a = alpha,
            .blendMode = mode,
        };
    }

    wxWindow* PreferencesDialog::CreateGraphicsTab(wxWindow* parent)
    {
        auto* scroll = MakeScrollableTab(parent, m_scrollPages);
        auto* layout = new wxBoxSizer(wxVERTICAL);

        auto addSection = [&](const wxString& title) -> SectionBox* {
            m_sections.push_back(std::make_unique<SectionBox>(scroll, title, kPrefLabelWidthDip));
            return m_sections.back().get();
        };

        // Viewport & Rendering
        auto* renderSec = addSection("Viewport & Rendering");

        m_floorVisModeChoice = MakeChoice(renderSec->Host());
        m_floorVisModeChoice->Append("Client Visible (Tibia line-of-sight & roof rules)");
        m_floorVisModeChoice->Append("All Visible (Renders every floor below active)");
        renderSec->AddFormRow("Show All Floors Mode:", m_floorVisModeChoice, true);

        auto* shadeRow = new wxBoxSizer(wxHORIZONTAL);
        m_higherFloorShadeSlider = new wxSlider(renderSec->Host(), wxID_ANY, 50, 0, 100);
        m_higherFloorShadeSlider->SetMinSize(FromDIP(wxSize(180, 26)));
        shadeRow->Add(m_higherFloorShadeSlider, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, FromDIP(8)));
        m_higherFloorShadeLbl
            = new wxStaticText(renderSec->Host(), wxID_ANY, "50%", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxST_NO_AUTORESIZE);
        m_higherFloorShadeLbl->SetMinSize(wxSize(FromDIP(46), -1));
        m_higherFloorShadeLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_higherFloorShadeLbl->SetBackgroundColour(renderSec->Host()->GetBackgroundColour());
        shadeRow->Add(m_higherFloorShadeLbl, wxSizerFlags().CenterVertical());
        renderSec->AddFormSizerRow("Higher Floor Shading:", shadeRow, true);
        m_higherFloorShadeSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) { UpdateHigherFloorShadeLabel(); });

        m_vsyncChoice = MakeChoice(renderSec->Host());
        m_vsyncChoice->Append("Off (Uncapped frame rate)");
        m_vsyncChoice->Append("On (Synchronized to display refresh)");
        m_vsyncChoice->Append("Adaptive (Dynamic swap rate)");
        renderSec->AddFormRow("Vertical Sync (VSync):", m_vsyncChoice, true);

        m_antiAliasingChk = AddCheckBoxRow(renderSec, "Enable anti-aliasing (smooth bilinear filtering)");
        m_hideItemsZoomedChk = AddCheckBoxRow(renderSec, "Hide loose items when zoomed out");
        m_useMemcachedSpritesChk = AddCheckBoxRow(renderSec, "Cache sprites in memory (requires restart to take effect)");
        m_showFpsChk = AddCheckBoxRow(renderSec, "Show real-time FPS counter in status bar");
        layout->Add(renderSec->Sizer(), wxSizerFlags().Expand().Border(wxALL, Theme::Grid(3)));

        // Hardware Profile
        auto* hwSec = addSection("Hardware Optimization Profile");

        const auto& specs = HardwareProfileManager::get().getSpecs();
        const auto detectedTier = HardwareProfileManager::get().getDetectedTier();
        const std::string tierName(HardwareProfileManager::getTierName(detectedTier));
        m_hardwareProfileChoice = MakeChoice(hwSec->Host());
        m_hardwareProfileChoice->Append(wxstr(std::format("Auto-Detect (Recommended: {})", tierName)));
        m_hardwareProfileChoice->Append("Low-End (Power Saver / 2 GB VRAM / 2 Threads)");
        m_hardwareProfileChoice->Append("Medium (Balanced / 4-6 GB VRAM / 4 Threads)");
        m_hardwareProfileChoice->Append("High (High-Performance / 8+ GB VRAM / Max Threads)");
        hwSec->AddFormRow("Profile Mode:", m_hardwareProfileChoice, true);

        const std::string gpuStr = specs.gpu_renderer.empty() ? "GPU" : specs.gpu_renderer;
        m_hardwareSpecsLbl = new wxStaticText(
            hwSec->Host(), wxID_ANY,
            wxstr(std::format(
                "Detected: {} CPU threads | {:.1f} GB RAM | {} ({} MB VRAM) | Recommended: {}", specs.cpu_cores,
                specs.total_ram_mb / 1024.0, gpuStr, specs.dedicated_vram_mb, tierName
            ))
        );
        m_hardwareSpecsLbl->SetFont(Theme::GetFont(8, false));
        m_hardwareSpecsLbl->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_hardwareSpecsLbl->SetBackgroundColour(hwSec->Host()->GetBackgroundColour());
        m_hardwareSpecsLbl->Wrap(FromDIP(600));
        hwSec->AddFullRow(m_hardwareSpecsLbl, 2);
        layout->Add(hwSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        // Palette & Brush Preview
        auto* cursorSec = addSection("Palette & Brush Preview");
        m_iconBgChoice = MakeChoice(cursorSec->Host());
        m_iconBgChoice->Append("Black background");
        m_iconBgChoice->Append("Gray background");
        m_iconBgChoice->Append("White background");
        cursorSec->AddFormRow("Icon Background:", m_iconBgChoice, true);
        m_cursorOutlineChk = AddCheckBoxRow(cursorSec, "Show tile outline in brush preview");
        m_iconShadowChk = AddCheckBoxRow(cursorSec, "Use icon selection shadow in palettes");
        layout->Add(cursorSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        // Zone & Overlay Appearance
        auto* zoneSec = addSection("Zone & Overlay Appearance");
        m_zoneBordersEnabledChk = AddCheckBoxRow(zoneSec, "Draw outer 2px borders around zones, blocking tiles, and spawns");
        for (size_t i = 0; i < kOverlayMappings.size(); ++i) {
            m_overlayRows[i] = CreateRgbaRow(zoneSec, kOverlayMappings[i].label);
        }
        m_resetOverlaysBtn = new wxButton(zoneSec->Host(), wxID_ANY, "Reset Overlays to Defaults");
        m_resetOverlaysBtn->SetMinSize(wxSize(-1, FromDIP(28)));
        ApplyThemeButtonStyle(m_resetOverlaysBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        m_resetOverlaysBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            m_zoneBordersEnabledChk->SetValue(kOverlayDefaults.zoneBordersEnabled);
            for (size_t i = 0; i < kOverlayMappings.size(); ++i) {
                ApplyRgbaToRow(m_overlayRows[i], kOverlayDefaults.*(kOverlayMappings[i].member));
            }
        });
        zoneSec->AddFormRow("", m_resetOverlaysBtn, false);
        layout->Add(zoneSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        // Screenshots
        auto* ssSec = addSection("Screenshots");
        m_screenshotDirRow = new PathPickerRow(ssSec->Host(), true);
        m_screenshotDirRow->SetHint("Default editor screenshots folder");
        ssSec->AddFormRow("Directory:", m_screenshotDirRow, true);

        m_screenshotFormatChoice = MakeChoice(ssSec->Host());
        m_screenshotFormatChoice->SetMinSize(FromDIP(wxSize(120, 28)));
        m_screenshotFormatChoice->Append("PNG");
        m_screenshotFormatChoice->Append("JPG");
        m_screenshotFormatChoice->Append("BMP");
        m_screenshotFormatChoice->Append("TGA");
        m_screenshotFormatChoice->SetToolTip("File format used when capturing viewport screenshots (F10).");
        ssSec->AddFormRow("Format:", m_screenshotFormatChoice, false);
        layout->Add(ssSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        scroll->SetSizer(layout);
        scroll->FitInside();
        return scroll;
    }

    wxWindow* PreferencesDialog::CreateInterfaceTab(wxWindow* parent)
    {
        auto* scroll = MakeScrollableTab(parent, m_scrollPages);
        auto* layout = new wxBoxSizer(wxVERTICAL);

        auto addSection = [&](const wxString& title) -> SectionBox* {
            m_sections.push_back(std::make_unique<SectionBox>(scroll, title, kPrefLabelWidthDip));
            return m_sections.back().get();
        };

        auto* mouseSec = addSection("Navigation & Mouse Controls");
        m_switchMouseButtonsChk = AddCheckBoxRow(mouseSec, "Switch mouse buttons (swap middle and right click)");
        m_doubleClickPropsChk = AddCheckBoxRow(mouseSec, "Double click opens item / tile properties");
        m_invertScrollChk = AddCheckBoxRow(mouseSec, "Invert map drag direction (RTS-style)");

        auto* scrollRow = new wxBoxSizer(wxHORIZONTAL);
        m_scrollSpeedSlider = new wxSlider(mouseSec->Host(), wxID_ANY, 35, 1, 100);
        m_scrollSpeedSlider->SetMinSize(FromDIP(wxSize(180, 26)));
        scrollRow->Add(m_scrollSpeedSlider, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, FromDIP(8)));
        m_scrollSpeedLbl
            = new wxStaticText(mouseSec->Host(), wxID_ANY, "3.5x", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxST_NO_AUTORESIZE);
        m_scrollSpeedLbl->SetMinSize(wxSize(FromDIP(46), -1));
        m_scrollSpeedLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_scrollSpeedLbl->SetBackgroundColour(mouseSec->Host()->GetBackgroundColour());
        scrollRow->Add(m_scrollSpeedLbl, wxSizerFlags().CenterVertical());
        mouseSec->AddFormSizerRow("Scroll Speed:", scrollRow, true);

        auto* zoomRow = new wxBoxSizer(wxHORIZONTAL);
        m_zoomSpeedSlider = new wxSlider(mouseSec->Host(), wxID_ANY, 14, 1, 100);
        m_zoomSpeedSlider->SetMinSize(FromDIP(wxSize(180, 26)));
        zoomRow->Add(m_zoomSpeedSlider, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, FromDIP(8)));
        m_zoomSpeedLbl
            = new wxStaticText(mouseSec->Host(), wxID_ANY, "1.4x", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxST_NO_AUTORESIZE);
        m_zoomSpeedLbl->SetMinSize(wxSize(FromDIP(46), -1));
        m_zoomSpeedLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_zoomSpeedLbl->SetBackgroundColour(mouseSec->Host()->GetBackgroundColour());
        zoomRow->Add(m_zoomSpeedLbl, wxSizerFlags().CenterVertical());
        mouseSec->AddFormSizerRow("Zoom Speed:", zoomRow, true);

        m_scrollSpeedSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) { UpdateSpeedLabels(); });
        m_zoomSpeedSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) { UpdateSpeedLabels(); });
        layout->Add(mouseSec->Sizer(), wxSizerFlags().Expand().Border(wxALL, Theme::Grid(3)));

        auto* styleSec = addSection("Palettes & Appearance");
        m_paletteStyleChoice = MakeChoice(styleSec->Host());
        m_paletteStyleChoice->Append("32x32 px (Standard)");
        m_paletteStyleChoice->Append("64x64 px (Large)");
        m_paletteStyleChoice->Append("128x128 px (Extra Large)");
        m_paletteStyleChoice->Append("List style");
        styleSec->AddFormRow("Palette Icon Size:", m_paletteStyleChoice, true);

        m_themeChoice = MakeChoice(styleSec->Host());
        m_themeChoice->Append("System Default");
        m_themeChoice->Append("Dark Theme");
        m_themeChoice->Append("Light Theme");
        styleSec->AddFormRow("Theme:", m_themeChoice, true);
        layout->Add(styleSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        auto* densitySec = addSection("Icon Density");
        for (size_t i = 0; i < kIconDensityMappings.size(); ++i) {
            m_iconDensityChks[i] = AddCheckBoxRow(densitySec, kIconDensityMappings[i].label);
        }
        layout->Add(densitySec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        scroll->SetSizer(layout);
        scroll->FitInside();
        return scroll;
    }

    wxWindow* PreferencesDialog::CreateCompatibilityTab(wxWindow* parent)
    {
        auto* scroll = MakeScrollableTab(parent, m_scrollPages);
        auto* layout = new wxBoxSizer(wxVERTICAL);

        auto addSection = [&](const wxString& title) -> SectionBox* {
            m_sections.push_back(std::make_unique<SectionBox>(scroll, title, kPrefLabelWidthDip));
            return m_sections.back().get();
        };

        auto* wpSec = addSection("Waypoints");
        m_waypointStorageChoice = MakeChoice(wpSec->Host());
        m_waypointStorageChoice->Append("In OTBM (Recommended / Standard)");
        m_waypointStorageChoice->Append("External XML (<map>-waypoint.xml)");
        m_waypointStorageChoice->Append("Both (OTBM and XML)");
        wpSec->AddFormRow("Waypoint Storage:", m_waypointStorageChoice, true);

        m_compatNoticeLbl = new wxStaticText(
            wpSec->Host(), wxID_ANY,
            "When opening a map, waypoints in OTBM and/or external XML load and merge automatically. On save, waypoints migrate to your "
            "chosen format."
        );
        m_compatNoticeLbl->SetFont(Theme::GetFont(8, false));
        m_compatNoticeLbl->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_compatNoticeLbl->SetBackgroundColour(wpSec->Host()->GetBackgroundColour());
        m_compatNoticeLbl->Wrap(FromDIP(600));
        wpSec->AddFullRow(m_compatNoticeLbl, 2);
        layout->Add(wpSec->Sizer(), wxSizerFlags().Expand().Border(wxALL, Theme::Grid(3)));

        auto* otbmSec = addSection("OTBM Serialization");
        m_useOtbm4AllChk = AddCheckBoxRow(
            otbmSec, "Force OTBM version 4 for all saved maps", "Saves all maps using OTBM v4 regardless of legacy header compatibility."
        );
        m_saveOtbMagicChk = AddCheckBoxRow(
            otbmSec, "Write explicit \"OTBM\" header magic bytes on save",
            "Writes 'OTBM' instead of zero bytes in the 4-byte file identifier when saving OTBM files."
        );
        layout->Add(otbmSec->Sizer(), wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));

        scroll->SetSizer(layout);
        scroll->FitInside();
        return scroll;
    }

    void PreferencesDialog::LoadFromSettings()
    {
        PreferenceDraft draft;
        draft.welcomeDialog = g_settings.getBoolean(Config::WELCOME_DIALOG);
        draft.useUpdater = g_settings.getBoolean(Config::USE_UPDATER);
        draft.onlyOneInstance = g_settings.getBoolean(Config::ONLY_ONE_INSTANCE);
        draft.alwaysMakeBackup = g_settings.getBoolean(Config::ALWAYS_MAKE_BACKUP);
        draft.showTilesetEditor = g_settings.getBoolean(Config::SHOW_TILESET_EDITOR);
        draft.showLoadWarningsDialog = g_settings.getBoolean(Config::SHOW_LOAD_WARNINGS_DIALOG);
        draft.showMissingItemsWarning = g_settings.getBoolean(Config::SHOW_MISSING_ITEMS_WARNING);
        draft.undoSize = std::clamp(g_settings.getInteger(Config::UNDO_SIZE), 10, 50000);
        draft.undoMemSize = std::clamp(g_settings.getInteger(Config::UNDO_MEM_SIZE), 5, 4096);
        draft.workerThreads = std::clamp(g_settings.getInteger(Config::WORKER_THREADS), 1, 64);
        draft.replaceSize = std::clamp(g_settings.getInteger(Config::REPLACE_SIZE), 0, 100000);
        draft.searchResultsLimit = std::clamp(g_settings.getInteger(Config::SEARCH_RESULTS_LIMIT), 100, 1000000);
        draft.minimapUpdateDelay = std::clamp(g_settings.getInteger(Config::MINIMAP_UPDATE_DELAY), 50, 5000);
        draft.copyPositionFormat = static_cast<int>(PositionFormatFromSetting(g_settings.getInteger(Config::COPY_POSITION_FORMAT)));

        draft.floorVisibilityMode = static_cast<int>(SanitizeFloorVisibilityMode(g_settings.getInteger(Config::FLOOR_VISIBILITY_MODE)));
        draft.higherFloorShading = std::clamp(g_settings.getInteger(Config::TRANSPARENT_FLOORS_SHADE), 0, 100);
        draft.groupActions = g_settings.getBoolean(Config::GROUP_ACTIONS);
        draft.houseBrushRemoveItems = g_settings.getBoolean(Config::HOUSE_BRUSH_REMOVE_ITEMS);
        draft.autoAssignDoorId = g_settings.getBoolean(Config::AUTO_ASSIGN_DOORID);
        draft.doodadBrushEraseLike = g_settings.getBoolean(Config::DOODAD_BRUSH_ERASE_LIKE);
        draft.eraserLeaveUnique = g_settings.getBoolean(Config::ERASER_LEAVE_UNIQUE);
        draft.autoCreateSpawn = g_settings.getBoolean(Config::AUTO_CREATE_SPAWN);
        draft.warnDuplicateId = g_settings.getBoolean(Config::WARN_FOR_DUPLICATE_ID);
        draft.rawLikeSimone = g_settings.getBoolean(Config::RAW_LIKE_SIMONE);
        draft.mergeMove = g_settings.getBoolean(Config::MERGE_MOVE);
        draft.mergePaste = g_settings.getBoolean(Config::MERGE_PASTE);
        draft.borderizeDrag = g_settings.getBoolean(Config::BORDERIZE_DRAG);
        draft.borderizePaste = g_settings.getBoolean(Config::BORDERIZE_PASTE);
        draft.borderizeDragThreshold = std::clamp(g_settings.getInteger(Config::BORDERIZE_DRAG_THRESHOLD), 0, 1000000);
        draft.borderizePasteThreshold = std::clamp(g_settings.getInteger(Config::BORDERIZE_PASTE_THRESHOLD), 0, 1000000);

        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(g_settings.getInteger(Config::VSYNC_MODE)));
        draft.antiAliasing = g_settings.getBoolean(Config::ANTI_ALIASING);
        draft.hideItemsWhenZoomed = g_settings.getBoolean(Config::HIDE_ITEMS_WHEN_ZOOMED);
        draft.useMemcachedSprites = g_settings.getBoolean(Config::USE_MEMCACHED_SPRITES_TO_SAVE);
        draft.showFpsCounter = g_settings.getBoolean(Config::SHOW_FPS_COUNTER);
        draft.hardwareProfileMode = std::clamp(g_settings.getInteger(Config::HARDWARE_PROFILE_MODE), 0, 3);
        draft.useGuiSelectionShadow = g_settings.getBoolean(Config::USE_GUI_SELECTION_SHADOW);
        draft.iconBackground = g_settings.getInteger(Config::ICON_BACKGROUND);
        draft.screenshotDirectory = g_settings.getString(Config::SCREENSHOT_DIRECTORY);
        draft.screenshotFormat = NormalizeScreenshotFormat(g_settings.getString(Config::SCREENSHOT_FORMAT));

        draft.overlays.cursorShowOutline = g_settings.getBoolean(Config::CURSOR_SHOW_OUTLINE);
        draft.overlays.zoneBordersEnabled = g_settings.getBoolean(Config::ZONE_BORDERS_ENABLED);
        for (const auto& m : kOverlayMappings) {
            draft.overlays.*(m.member) = ReadRgbaFromSettings(m.r, m.g, m.b, m.a, m.mode);
        }

        draft.switchMouseButtons = g_settings.getBoolean(Config::SWITCH_MOUSEBUTTONS);
        draft.doubleClickProperties = g_settings.getBoolean(Config::DOUBLECLICK_PROPERTIES);
        const float scrollSpd = g_settings.getFloat(Config::SCROLL_SPEED);
        draft.invertScroll = scrollSpd < 0.0f;
        draft.scrollSpeedSlider = SpeedFloatToSlider(scrollSpd, 1, 1000);
        draft.zoomSpeedSlider = SpeedFloatToSlider(g_settings.getFloat(Config::ZOOM_SPEED), 1, 1000);
        draft.paletteDynamicStyle = g_settings.getString(Config::PALETTE_DYNAMIC_STYLE);
        draft.paletteTileSize = g_settings.getInteger(Config::PALETTE_TILE_SIZE);
        draft.theme = std::clamp(g_settings.getInteger(Config::THEME), 0, 2);
        for (const auto& m : kIconDensityMappings) {
            draft.*(m.member) = g_settings.getBoolean(m.key);
        }

        const int wp = g_settings.getInteger(Config::WAYPOINT_STORAGE_FORMAT);
        draft.waypointStorageFormat = (wp >= 0 && wp <= 2) ? wp : 0;
        draft.useOtbm4ForAllMaps = g_settings.getBoolean(Config::USE_OTBM_4_FOR_ALL_MAPS);
        draft.saveWithOtbMagicNumber = g_settings.getBoolean(Config::SAVE_WITH_OTB_MAGIC_NUMBER);

        PopulateFromDraft(draft);
    }

    void PreferencesDialog::PopulateFromDraft(const PreferenceDraft& draft)
    {
        m_welcomeDialogChk->SetValue(draft.welcomeDialog);
        m_useUpdaterChk->SetValue(draft.useUpdater);
        m_onlyOneInstanceChk->SetValue(draft.onlyOneInstance);
        m_alwaysMakeBackupChk->SetValue(draft.alwaysMakeBackup);
        m_enableTilesetEditChk->SetValue(draft.showTilesetEditor);
        m_showLoadWarningsChk->SetValue(draft.showLoadWarningsDialog);
        m_showMissingItemsWarnChk->SetValue(draft.showMissingItemsWarning);
        m_undoSizeSpin->SetValue(draft.undoSize);
        m_undoMemSizeSpin->SetValue(draft.undoMemSize);
        m_workerThreadsSpin->SetValue(draft.workerThreads);
        m_replaceSizeSpin->SetValue(draft.replaceSize);
        m_searchLimitSpin->SetValue(draft.searchResultsLimit);
        m_minimapDelaySpin->SetValue(draft.minimapUpdateDelay);
        m_copyPosFormatChoice->SetSelection(std::clamp(draft.copyPositionFormat, 0, static_cast<int>(m_copyPosFormatChoice->GetCount()) - 1)
        );
        UpdatePositionPreview();

        m_floorVisModeChoice->SetSelection(std::clamp(draft.floorVisibilityMode, 0, 1));
        m_higherFloorShadeSlider->SetValue(std::clamp(draft.higherFloorShading, 0, 100));
        UpdateHigherFloorShadeLabel();
        m_autoAssignDoorIdChk->SetValue(draft.autoAssignDoorId);
        m_eraserLeaveUniqueChk->SetValue(draft.eraserLeaveUnique);
        m_doodadEraseLikeChk->SetValue(draft.doodadBrushEraseLike);
        m_houseRemoveItemsChk->SetValue(draft.houseBrushRemoveItems);
        m_autoCreateSpawnChk->SetValue(draft.autoCreateSpawn);
        m_warnDuplicateIdChk->SetValue(draft.warnDuplicateId);
        m_rawLikeSimoneChk->SetValue(draft.rawLikeSimone);
        m_groupActionsChk->SetValue(draft.groupActions);
        m_mergeMoveChk->SetValue(draft.mergeMove);
        m_mergePasteChk->SetValue(draft.mergePaste);
        m_borderizeDragChk->SetValue(draft.borderizeDrag);
        m_borderizePasteChk->SetValue(draft.borderizePaste);
        m_borderizeDragThreshSpin->SetValue(draft.borderizeDragThreshold);
        m_borderizePasteThreshSpin->SetValue(draft.borderizePasteThreshold);

        m_vsyncChoice->SetSelection(std::clamp(draft.vsyncMode, 0, 2));
        m_antiAliasingChk->SetValue(draft.antiAliasing);
        m_hideItemsZoomedChk->SetValue(draft.hideItemsWhenZoomed);
        m_useMemcachedSpritesChk->SetValue(draft.useMemcachedSprites);
        m_showFpsChk->SetValue(draft.showFpsCounter);
        m_hardwareProfileChoice->SetSelection(std::clamp(draft.hardwareProfileMode, 0, 3));
        m_iconShadowChk->SetValue(draft.useGuiSelectionShadow);
        m_cursorOutlineChk->SetValue(draft.overlays.cursorShowOutline);

        if (draft.iconBackground == 255) {
            m_iconBgChoice->SetSelection(2);
        } else if (draft.iconBackground == 88) {
            m_iconBgChoice->SetSelection(1);
        } else {
            m_iconBgChoice->SetSelection(0);
        }

        m_zoneBordersEnabledChk->SetValue(draft.overlays.zoneBordersEnabled);
        for (size_t i = 0; i < kOverlayMappings.size(); ++i) {
            ApplyRgbaToRow(m_overlayRows[i], draft.overlays.*(kOverlayMappings[i].member));
        }

        m_screenshotDirRow->SetPath(wxstr(draft.screenshotDirectory));
        const int ssIdx = (draft.screenshotFormat == "jpg") ? 1
            : (draft.screenshotFormat == "bmp")             ? 2
            : (draft.screenshotFormat == "tga")             ? 3
                                                            : 0;
        m_screenshotFormatChoice->SetSelection(ssIdx);

        m_switchMouseButtonsChk->SetValue(draft.switchMouseButtons);
        m_doubleClickPropsChk->SetValue(draft.doubleClickProperties);
        m_invertScrollChk->SetValue(draft.invertScroll);
        m_scrollSpeedSlider->SetRange(1, std::max(100, draft.scrollSpeedSlider));
        m_scrollSpeedSlider->SetValue(std::max(1, draft.scrollSpeedSlider));
        m_zoomSpeedSlider->SetRange(1, std::max(100, draft.zoomSpeedSlider));
        m_zoomSpeedSlider->SetValue(std::max(1, draft.zoomSpeedSlider));
        UpdateSpeedLabels();
        m_initialPaletteStyle = draft.paletteDynamicStyle;
        m_initialPaletteSelection = PaletteStyleSelectionIndex(draft.paletteDynamicStyle);
        m_paletteStyleChoice->SetSelection(m_initialPaletteSelection);
        m_themeChoice->SetSelection(std::clamp(draft.theme, 0, 2));
        for (size_t i = 0; i < kIconDensityMappings.size(); ++i) {
            if (m_iconDensityChks[i]) {
                m_iconDensityChks[i]->SetValue(draft.*(kIconDensityMappings[i].member));
            }
        }

        m_waypointStorageChoice->SetSelection(std::clamp(draft.waypointStorageFormat, 0, 2));
        m_useOtbm4AllChk->SetValue(draft.useOtbm4ForAllMaps);
        m_saveOtbMagicChk->SetValue(draft.saveWithOtbMagicNumber);
    }

    PreferenceDraft PreferencesDialog::ReadDraftFromUi() const
    {
        PreferenceDraft draft;
        draft.welcomeDialog = m_welcomeDialogChk->GetValue();
        draft.useUpdater = m_useUpdaterChk->GetValue();
        draft.onlyOneInstance = m_onlyOneInstanceChk->GetValue();
        draft.alwaysMakeBackup = m_alwaysMakeBackupChk->GetValue();
        draft.showTilesetEditor = m_enableTilesetEditChk->GetValue();
        draft.showLoadWarningsDialog = m_showLoadWarningsChk->GetValue();
        draft.showMissingItemsWarning = m_showMissingItemsWarnChk->GetValue();
        draft.undoSize = m_undoSizeSpin->GetValue();
        draft.undoMemSize = m_undoMemSizeSpin->GetValue();
        draft.workerThreads = m_workerThreadsSpin->GetValue();
        draft.replaceSize = m_replaceSizeSpin->GetValue();
        draft.searchResultsLimit = m_searchLimitSpin->GetValue();
        draft.minimapUpdateDelay = m_minimapDelaySpin->GetValue();
        draft.copyPositionFormat = std::max(0, m_copyPosFormatChoice->GetSelection());

        draft.floorVisibilityMode = static_cast<int>(SanitizeFloorVisibilityMode(m_floorVisModeChoice->GetSelection()));
        draft.higherFloorShading = m_higherFloorShadeSlider->GetValue();
        draft.autoAssignDoorId = m_autoAssignDoorIdChk->GetValue();
        draft.eraserLeaveUnique = m_eraserLeaveUniqueChk->GetValue();
        draft.doodadBrushEraseLike = m_doodadEraseLikeChk->GetValue();
        draft.houseBrushRemoveItems = m_houseRemoveItemsChk->GetValue();
        draft.autoCreateSpawn = m_autoCreateSpawnChk->GetValue();
        draft.warnDuplicateId = m_warnDuplicateIdChk->GetValue();
        draft.rawLikeSimone = m_rawLikeSimoneChk->GetValue();
        draft.groupActions = m_groupActionsChk->GetValue();
        draft.mergeMove = m_mergeMoveChk->GetValue();
        draft.mergePaste = m_mergePasteChk->GetValue();
        draft.borderizeDrag = m_borderizeDragChk->GetValue();
        draft.borderizePaste = m_borderizePasteChk->GetValue();
        draft.borderizeDragThreshold = m_borderizeDragThreshSpin->GetValue();
        draft.borderizePasteThreshold = m_borderizePasteThreshSpin->GetValue();

        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(m_vsyncChoice->GetSelection()));
        draft.antiAliasing = m_antiAliasingChk->GetValue();
        draft.hideItemsWhenZoomed = m_hideItemsZoomedChk->GetValue();
        draft.useMemcachedSprites = m_useMemcachedSpritesChk->GetValue();
        draft.showFpsCounter = m_showFpsChk->GetValue();
        draft.hardwareProfileMode = std::clamp(m_hardwareProfileChoice->GetSelection(), 0, 3);
        draft.useGuiSelectionShadow = m_iconShadowChk->GetValue();
        draft.iconBackground = (m_iconBgChoice->GetSelection() == 2) ? 255 : (m_iconBgChoice->GetSelection() == 1) ? 88 : 0;

        draft.overlays.cursorShowOutline = m_cursorOutlineChk->GetValue();
        draft.overlays.zoneBordersEnabled = m_zoneBordersEnabledChk->GetValue();
        for (size_t i = 0; i < kOverlayMappings.size(); ++i) {
            draft.overlays.*(kOverlayMappings[i].member) = ReadRgbaFromRow(m_overlayRows[i]);
        }

        const wxString ssDir = m_screenshotDirRow->GetPath();
        draft.screenshotDirectory = ssDir.Strip(wxString::both).IsEmpty() ? std::string() : nstr(ssDir);
        draft.screenshotFormat = NormalizeScreenshotFormat(nstr(m_screenshotFormatChoice->GetStringSelection()));

        draft.switchMouseButtons = m_switchMouseButtonsChk->GetValue();
        draft.doubleClickProperties = m_doubleClickPropsChk->GetValue();
        draft.invertScroll = m_invertScrollChk->GetValue();
        draft.scrollSpeedSlider = m_scrollSpeedSlider->GetValue();
        draft.zoomSpeedSlider = m_zoomSpeedSlider->GetValue();
        const int styleSel = m_paletteStyleChoice->GetSelection();
        draft.paletteDynamicStyle
            = (styleSel == m_initialPaletteSelection) ? m_initialPaletteStyle : PaletteStyleFromSelectionIndex(styleSel);
        draft.paletteTileSize = TileSizeForPaletteStyle(draft.paletteDynamicStyle, g_settings.getInteger(Config::PALETTE_TILE_SIZE));
        draft.theme = std::clamp(m_themeChoice->GetSelection(), 0, 2);
        for (size_t i = 0; i < kIconDensityMappings.size(); ++i) {
            if (m_iconDensityChks[i]) {
                draft.*(kIconDensityMappings[i].member) = m_iconDensityChks[i]->GetValue();
            }
        }

        draft.waypointStorageFormat = std::clamp(m_waypointStorageChoice->GetSelection(), 0, 2);
        draft.useOtbm4ForAllMaps = m_useOtbm4AllChk->GetValue();
        draft.saveWithOtbMagicNumber = m_saveOtbMagicChk->GetValue();
        return draft;
    }

    bool PreferencesDialog::SaveSettings()
    {
        const PreferenceDraft draft = ReadDraftFromUi();

        const bool prevTilesetEdit = g_settings.getBoolean(Config::SHOW_TILESET_EDITOR);
        const int prevFloorVis = g_settings.getInteger(Config::FLOOR_VISIBILITY_MODE);
        const int prevHigherShade = g_settings.getInteger(Config::TRANSPARENT_FLOORS_SHADE);
        const int prevIconBg = g_settings.getInteger(Config::ICON_BACKGROUND);
        const bool prevMemcached = g_settings.getBoolean(Config::USE_MEMCACHED_SPRITES);
        const auto prevVsync = sanitizeVSyncMode(g_settings.getInteger(Config::VSYNC_MODE));
        const int prevHardwareProfile = g_settings.getInteger(Config::HARDWARE_PROFILE_MODE);
        const std::string prevPaletteStyle = g_settings.getString(Config::PALETTE_DYNAMIC_STYLE);
        const int prevTheme = g_settings.getInteger(Config::THEME);

        bool paletteRebuildNeeded = (prevTilesetEdit != draft.showTilesetEditor) || (prevPaletteStyle != draft.paletteDynamicStyle);

        // General
        g_settings.setInteger(Config::WELCOME_DIALOG, draft.welcomeDialog);
        g_settings.setInteger(Config::USE_UPDATER, draft.useUpdater);
        g_settings.setInteger(Config::ONLY_ONE_INSTANCE, draft.onlyOneInstance);
        g_settings.setInteger(Config::ALWAYS_MAKE_BACKUP, draft.alwaysMakeBackup);
        g_settings.setInteger(Config::SHOW_TILESET_EDITOR, draft.showTilesetEditor);
        g_settings.setInteger(Config::SHOW_LOAD_WARNINGS_DIALOG, draft.showLoadWarningsDialog);
        g_settings.setInteger(Config::SHOW_MISSING_ITEMS_WARNING, draft.showMissingItemsWarning);
        g_settings.setInteger(Config::UNDO_SIZE, draft.undoSize);
        g_settings.setInteger(Config::UNDO_MEM_SIZE, draft.undoMemSize);
        g_settings.setInteger(Config::WORKER_THREADS, draft.workerThreads);
        g_settings.setInteger(Config::REPLACE_SIZE, draft.replaceSize);
        g_settings.setInteger(Config::SEARCH_RESULTS_LIMIT, draft.searchResultsLimit);
        g_settings.setInteger(Config::MINIMAP_UPDATE_DELAY, draft.minimapUpdateDelay);
        g_settings.setInteger(Config::COPY_POSITION_FORMAT, draft.copyPositionFormat);

        // Editor
        g_settings.setInteger(Config::FLOOR_VISIBILITY_MODE, draft.floorVisibilityMode);
        g_settings.setInteger(Config::TRANSPARENT_FLOORS_SHADE, draft.higherFloorShading);
        g_settings.setInteger(Config::AUTO_ASSIGN_DOORID, draft.autoAssignDoorId);
        g_settings.setInteger(Config::ERASER_LEAVE_UNIQUE, draft.eraserLeaveUnique);
        g_settings.setInteger(Config::DOODAD_BRUSH_ERASE_LIKE, draft.doodadBrushEraseLike);
        g_settings.setInteger(Config::HOUSE_BRUSH_REMOVE_ITEMS, draft.houseBrushRemoveItems);
        g_settings.setInteger(Config::AUTO_CREATE_SPAWN, draft.autoCreateSpawn);
        g_settings.setInteger(Config::WARN_FOR_DUPLICATE_ID, draft.warnDuplicateId);
        g_settings.setInteger(Config::RAW_LIKE_SIMONE, draft.rawLikeSimone);
        g_settings.setInteger(Config::GROUP_ACTIONS, draft.groupActions);
        g_settings.setInteger(Config::MERGE_MOVE, draft.mergeMove);
        g_settings.setInteger(Config::MERGE_PASTE, draft.mergePaste);
        g_settings.setInteger(Config::BORDERIZE_DRAG, draft.borderizeDrag);
        g_settings.setInteger(Config::BORDERIZE_PASTE, draft.borderizePaste);
        g_settings.setInteger(Config::BORDERIZE_DRAG_THRESHOLD, draft.borderizeDragThreshold);
        g_settings.setInteger(Config::BORDERIZE_PASTE_THRESHOLD, draft.borderizePasteThreshold);

        // Graphics
        const auto requestedVsync = sanitizeVSyncMode(draft.vsyncMode);
        g_settings.setInteger(Config::VSYNC_MODE, static_cast<int>(requestedVsync));
        g_settings.setInteger(Config::ANTI_ALIASING, draft.antiAliasing);
        g_settings.setInteger(Config::HIDE_ITEMS_WHEN_ZOOMED, draft.hideItemsWhenZoomed);
        g_settings.setInteger(Config::USE_MEMCACHED_SPRITES_TO_SAVE, draft.useMemcachedSprites);
        g_settings.setInteger(Config::SHOW_FPS_COUNTER, draft.showFpsCounter);
        g_settings.setInteger(Config::USE_GUI_SELECTION_SHADOW, draft.useGuiSelectionShadow);

        if (prevIconBg != draft.iconBackground) {
            g_gui.gfx.cleanSoftwareSprites();
        }
        g_settings.setInteger(Config::ICON_BACKGROUND, draft.iconBackground);

        g_settings.setInteger(Config::CURSOR_SHOW_OUTLINE, draft.overlays.cursorShowOutline);
        g_settings.setInteger(Config::ZONE_BORDERS_ENABLED, draft.overlays.zoneBordersEnabled);
        for (const auto& m : kOverlayMappings) {
            WriteRgbaToSettings(draft.overlays.*(m.member), m.r, m.g, m.b, m.a, m.mode);
        }

        g_settings.setString(Config::SCREENSHOT_DIRECTORY, draft.screenshotDirectory);
        g_settings.setString(Config::SCREENSHOT_FORMAT, draft.screenshotFormat);

        // Interface
        g_settings.setInteger(Config::SWITCH_MOUSEBUTTONS, draft.switchMouseButtons);
        g_settings.setInteger(Config::DOUBLECLICK_PROPERTIES, draft.doubleClickProperties);
        g_settings.setFloat(Config::SCROLL_SPEED, SliderToSpeedFloat(draft.scrollSpeedSlider, draft.invertScroll));
        g_settings.setFloat(Config::ZOOM_SPEED, SliderToSpeedFloat(draft.zoomSpeedSlider, false));
        g_settings.setString(Config::PALETTE_DYNAMIC_STYLE, draft.paletteDynamicStyle);
        g_settings.setInteger(Config::PALETTE_TILE_SIZE, draft.paletteTileSize);

        for (const auto& m : kIconDensityMappings) {
            const bool newVal = draft.*(m.member);
            if (g_settings.getBoolean(m.key) != newVal) {
                g_settings.setInteger(m.key, newVal);
                paletteRebuildNeeded = true;
            }
        }

        // Compatibility
        g_settings.setInteger(Config::WAYPOINT_STORAGE_FORMAT, draft.waypointStorageFormat);
        g_settings.setInteger(Config::USE_OTBM_4_FOR_ALL_MAPS, draft.useOtbm4ForAllMaps);
        g_settings.setInteger(Config::SAVE_WITH_OTB_MAGIC_NUMBER, draft.saveWithOtbMagicNumber);

        // Side effects
        if (prevHardwareProfile != draft.hardwareProfileMode) {
            g_settings.setInteger(Config::HARDWARE_PROFILE_MODE, draft.hardwareProfileMode);
            HardwareProfileManager::get().setProfileMode(static_cast<HardwareProfileMode>(draft.hardwareProfileMode));
        }

        if (prevTheme != draft.theme) {
            g_settings.setInteger(Config::THEME, draft.theme);
            Theme::setType(static_cast<Theme::Type>(draft.theme));
            paletteRebuildNeeded = true;
            RefreshTheme();
        }

        if (!g_settings.save()) {
            DialogUtil::PopupDialog(
                this, "Save Error", "Failed to save preferences to config.toml. Check file write permissions.", wxOK | wxICON_ERROR
            );
            return false;
        }

        m_initialPaletteStyle = draft.paletteDynamicStyle;
        m_initialPaletteSelection = PaletteStyleSelectionIndex(draft.paletteDynamicStyle);
        for (size_t i = 0; i < kOverlayMappings.size(); ++i) {
            const auto& ov = draft.overlays.*(kOverlayMappings[i].member);
            m_overlayRows[i].loadedAlpha = ov.a;
            m_overlayRows[i].loadedPercent = AlphaToOpacityPercent(ov.a);
        }

        if (paletteRebuildNeeded) {
            g_gui.RebuildPalettes();
        }
        g_gui.RefreshView();
        if (prevFloorVis != draft.floorVisibilityMode || prevHigherShade != draft.higherFloorShading) {
            g_gui.UpdateMinimap(true);
            g_gui.UpdateMenubar();
        }

        if (requestedVsync != prevVsync) {
            const auto vsyncSummary = g_gl_context.ReapplyVSyncToRegisteredCanvases();
            if (vsyncSummary.adaptive_fallback) {
                DialogUtil::PopupDialog(
                    this, "Adaptive VSync Unavailable",
                    "Adaptive VSync is not supported by the active OpenGL driver. Standard VSync has been enabled for this session "
                    "instead.",
                    wxOK | wxICON_WARNING
                );
            } else if (vsyncSummary.apply_failed) {
                DialogUtil::PopupDialog(
                    this, "VSync Apply Failed",
                    "The selected VSync mode could not be applied on the active OpenGL canvases. Rendering will continue using the driver "
                    "default.",
                    wxOK | wxICON_WARNING
                );
            }
        }

        if (prevMemcached != draft.useMemcachedSprites) {
            DialogUtil::PopupDialog(
                this, "Restart Required", "Changing sprite caching requires a restart of the application to take effect.",
                wxOK | wxICON_INFORMATION
            );
        }
        return true;
    }

    void PreferencesDialog::OnRestoreDefaults()
    {
        const int res = DialogUtil::PopupDialog(
            this, "Restore Default Settings", "Are you sure you want to restore all editor preferences to their default values?",
            wxYES_NO | wxICON_QUESTION
        );
        if (res != wxID_YES) {
            return;
        }
        PopulateFromDraft(MakeDefaultPreferenceDraft());
        SaveSettings();
    }

    void PreferencesDialog::UpdatePositionPreview()
    {
        if (m_copyPosPreviewLbl && m_copyPosFormatChoice) {
            const auto fmt = PositionFormatFromSetting(m_copyPosFormatChoice->GetSelection());
            m_copyPosPreviewLbl->SetLabelText(wxString::FromUTF8(FormatPosition(Position(512, 1024, 7), fmt)));
            m_copyPosPreviewLbl->GetParent()->Layout();
        }
    }

    void PreferencesDialog::UpdateHigherFloorShadeLabel()
    {
        if (m_higherFloorShadeLbl && m_higherFloorShadeSlider) {
            m_higherFloorShadeLbl->SetLabelText(wxstr(std::format("{}%", m_higherFloorShadeSlider->GetValue())));
        }
    }

    void PreferencesDialog::UpdateSpeedLabels()
    {
        if (m_scrollSpeedLbl && m_scrollSpeedSlider) {
            m_scrollSpeedLbl->SetLabelText(wxstr(std::format("{:.1f}x", m_scrollSpeedSlider->GetValue() / 10.0)));
        }
        if (m_zoomSpeedLbl && m_zoomSpeedSlider) {
            m_zoomSpeedLbl->SetLabelText(wxstr(std::format("{:.1f}x", m_zoomSpeedSlider->GetValue() / 10.0)));
        }
    }

    void PreferencesDialog::RebuildTabIcons()
    {
        if (!m_tabs) {
            return;
        }
        const wxColour tint = Theme::Get(Theme::Role::Text);
        wxVector<wxBitmapBundle> images;
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_GEAR, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_SLIDERS, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_PALETTE, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_COMPUTER_MOUSE, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_SERVER, tint));
        m_tabs->SetImages(images);
    }

    void PreferencesDialog::RefreshTheme()
    {
        Freeze();
        const wxColour surf = Theme::Get(Theme::Role::Surface);
        const wxColour inputBg = Theme::Get(Theme::Role::Background);
        const wxColour text = Theme::Get(Theme::Role::Text);
        const wxColour onAccent = Theme::Get(Theme::Role::TextOnAccent);
        const wxColour subtle = Theme::Get(Theme::Role::TextSubtle);
        SetBackgroundColour(surf);
        SetForegroundColour(text);

        if (m_tabs) {
            m_tabs->SetBackgroundColour(surf);
            m_tabs->SetForegroundColour(text);
            RebuildTabIcons();
        }
        for (auto* sw : m_scrollPages) {
            if (sw) {
                sw->SetBackgroundColour(surf);
            }
        }
        for (const auto& sec : m_sections) {
            if (sec) {
                sec->RefreshTheme();
            }
        }

        auto refreshRgbaRow = [&](RgbaRowControls& row) {
            if (row.swatch) {
                row.swatch->RefreshTheme();
            }
            if (row.opacitySpin) {
                row.opacitySpin->SetBackgroundColour(inputBg);
                row.opacitySpin->SetForegroundColour(text);
                row.opacitySpin->Refresh();
            }
            if (row.blendChoice) {
                row.blendChoice->SetBackgroundColour(inputBg);
                row.blendChoice->SetForegroundColour(text);
                row.blendChoice->Refresh();
            }
            for (auto* lbl : {row.opacityLabel, row.pctLabel, row.modeLabel}) {
                if (lbl) {
                    lbl->SetForegroundColour(subtle);
                    lbl->SetBackgroundColour(surf);
                    lbl->Refresh();
                }
            }
        };

        for (auto& r : m_overlayRows) {
            refreshRgbaRow(r);
        }
        if (m_screenshotDirRow) {
            m_screenshotDirRow->RefreshTheme();
        }
        if (m_copyPosPreviewLbl) {
            m_copyPosPreviewLbl->SetForegroundColour(Theme::Get(Theme::Role::Accent));
            m_copyPosPreviewLbl->SetBackgroundColour(surf);
        }
        for (auto* lbl : {m_hardwareSpecsLbl, m_compatNoticeLbl}) {
            if (lbl) {
                lbl->SetForegroundColour(subtle);
                lbl->SetBackgroundColour(surf);
            }
        }
        if (m_defaultsBtn) {
            m_defaultsBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_UNDO, text));
            ApplyThemeButtonStyle(m_defaultsBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        if (m_cancelBtn) {
            m_cancelBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK, text));
            ApplyThemeButtonStyle(m_cancelBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        if (m_applyBtn) {
            m_applyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SYNC, text));
            ApplyThemeButtonStyle(m_applyBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        }
        if (m_saveBtn) {
            m_saveBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_CHECK, onAccent));
            ApplyThemeButtonStyle(m_saveBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        }
        ApplyThemeButtonStyle(m_resetOverlaysBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        Thaw();
        Refresh();
    }

} // namespace rme::ui::dialogs
