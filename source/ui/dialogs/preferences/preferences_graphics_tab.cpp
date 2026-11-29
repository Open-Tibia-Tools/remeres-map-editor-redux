// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_graphics_tab.h"

#include <algorithm>
#include <array>
#include <format>
#include <string>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/stattext.h>

#include "app/preferences/preferences_model.h"
#include "rendering/core/floor_visibility_mode.h"
#include "rendering/core/hardware_profile.h"
#include "ui/controls/path_picker_row.h"
#include "ui/controls/section_box.h"
#include "ui/controls/themed_button.h"
#include "ui/managers/vsync_policy.h"
#include "ui/theme.h"
#include "util/common.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::OverlayDefaultsTable;
    using rme::app::preferences::PreferenceDraft;
    using rme::app::preferences::RgbaBlendDefault;
    using rme::ui::controls::PathPickerRow;

    namespace {

        struct OverlayRowSpec {
            const char* label;
            const char* tip;
            RgbaBlendDefault OverlayDefaultsTable::* member;
        };

        constexpr std::array<OverlayRowSpec, 9> kOverlayRowSpecs {{
            {"Zone Border:",
             "Color, opacity, and blend mode of the 2px outer perimeter drawn around zones, blocking tiles, spawns, and houses.",
             &OverlayDefaultsTable::zoneBorder},
            {"Protection Zone:", "Overlay tint and blend mode for Protection Zone (PZ) tiles where combat is disabled.",
             &OverlayDefaultsTable::zonePz},
            {"Non-PvP Zone:", "Overlay tint and blend mode for Non-PvP tiles.", &OverlayDefaultsTable::zoneNoPvp},
            {"No-Logout Zone:", "Overlay tint and blend mode for No-Logout zone tiles.", &OverlayDefaultsTable::zoneNoLogout},
            {"PvP Zone:", "Overlay tint and blend mode for PvP arena zone tiles.", &OverlayDefaultsTable::zonePvp},
            {"Blocking / Pathing:", "Overlay tint and blend mode highlighting unwalkable / path-blocking tiles.",
             &OverlayDefaultsTable::zoneBlocking},
            {"Spawn Radius:", "Overlay tint and blend mode highlighting monster and NPC spawn areas.", &OverlayDefaultsTable::zoneSpawn},
            {"Selected House:", "Overlay tint and blend mode highlighting tiles assigned to the currently selected house.",
             &OverlayDefaultsTable::houseActive},
            {"Other Houses:", "Overlay tint and blend mode highlighting tiles belonging to all other houses.",
             &OverlayDefaultsTable::houseInactive},
        }};

    } // namespace

    GraphicsPreferencesTab::GraphicsPreferencesTab(wxWindow* parent) :
        m_page(parent)
    {
        BuildRenderingSection();
        BuildHardwareSection();
        BuildPreviewSection();
        BuildOverlaySection();
        BuildScreenshotSection();
        m_page.Finish();
    }

    void GraphicsPreferencesTab::BuildRenderingSection()
    {
        auto* renderSec = m_page.AddSection("Viewport & Rendering");
        auto* host = renderSec->Host();

        m_floorVisModeChoice = MakeChoice(host);
        m_floorVisModeChoice->Append("Client Visible (Tibia line-of-sight & roof rules)");
        m_floorVisModeChoice->Append("All Visible (Renders every floor below active)");
        renderSec->AddFormRow(
            "Show All Floors Mode:", m_floorVisModeChoice, true,
            "Controls which floors render below/above the current floor when 'Show All Floors' is enabled."
        );

        auto* shadeRow = new wxBoxSizer(wxHORIZONTAL);
        m_higherFloorShadeSlider = new wxSlider(host, wxID_ANY, 50, 0, 100);
        m_higherFloorShadeSlider->SetMinSize(host->FromDIP(wxSize(180, 26)));
        shadeRow->Add(m_higherFloorShadeSlider, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, host->FromDIP(8)));
        m_higherFloorShadeLbl = new wxStaticText(host, wxID_ANY, "50%", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxST_NO_AUTORESIZE);
        m_higherFloorShadeLbl->SetMinSize(wxSize(host->FromDIP(46), -1));
        m_higherFloorShadeLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_higherFloorShadeLbl->SetBackgroundColour(host->GetBackgroundColour());
        shadeRow->Add(m_higherFloorShadeLbl, wxSizerFlags().CenterVertical());
        renderSec->AddFormSizerRow(
            "Higher Floor Shading:", shadeRow, true,
            "Controls how strongly lower floors are darkened when upper floors are visible (0% = none, 100% = full shade)."
        );
        m_higherFloorShadeSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) { UpdateHigherFloorShadeLabel(); });

        m_vsyncChoice = MakeChoice(host);
        m_vsyncChoice->Append("Off (Uncapped frame rate)");
        m_vsyncChoice->Append("On (Synchronized to display refresh)");
        m_vsyncChoice->Append("Adaptive (Dynamic swap rate)");
        renderSec->AddFormRow(
            "Vertical Sync (VSync):", m_vsyncChoice, true,
            "Synchronizes OpenGL canvas swaps with display refresh (Off = max FPS, On = no tearing, Adaptive = lowers latency below "
            "refresh)."
        );

        m_antiAliasingChk = AddCheckBoxRow(
            renderSec, "Enable anti-aliasing (smooth bilinear filtering)",
            "Enables bilinear sprite smoothing when zoomed; uncheck for crisp pixelated scaling."
        );
        m_hideItemsZoomedChk = AddCheckBoxRow(
            renderSec, "Hide loose items when zoomed out",
            "Skips rendering small non-ground items when zoomed far out to improve overview clarity and frame rate."
        );
        m_showFpsChk = AddCheckBoxRow(
            renderSec, "Show real-time FPS counter in status bar", "Displays live viewport frames-per-second in the bottom status bar."
        );
        m_page.Place(renderSec);
    }

    void GraphicsPreferencesTab::BuildHardwareSection()
    {
        auto* hwSec = m_page.AddSection("Hardware Optimization Profile");
        auto* host = hwSec->Host();

        const auto& specs = HardwareProfileManager::get().getSpecs();
        const auto detectedTier = HardwareProfileManager::get().getDetectedTier();
        const std::string tierName(HardwareProfileManager::getTierName(detectedTier));
        m_hardwareProfileChoice = MakeChoice(host);
        m_hardwareProfileChoice->Append(wxstr(std::format("Auto-Detect (Recommended: {})", tierName)));
        m_hardwareProfileChoice->Append("Low-End (Power Saver / 2 GB VRAM / 2 Threads)");
        m_hardwareProfileChoice->Append("Medium (Balanced / 4-6 GB VRAM / 4 Threads)");
        m_hardwareProfileChoice->Append("High (High-Performance / 8+ GB VRAM / Max Threads)");
        hwSec->AddFormRow(
            "Profile Mode:", m_hardwareProfileChoice, true,
            "Applies rendering cache, texture budget, and worker threading presets matching your CPU, RAM, and VRAM."
        );

        const std::string gpuStr = specs.gpu_renderer.empty() ? "GPU" : specs.gpu_renderer;
        m_hardwareSpecsLbl = new wxStaticText(
            host, wxID_ANY,
            wxstr(std::format(
                "Detected: {} CPU threads | {:.1f} GB RAM | {} ({} MB VRAM) | Recommended: {}", specs.cpu_cores,
                specs.total_ram_mb / 1024.0, gpuStr, specs.dedicated_vram_mb, tierName
            ))
        );
        m_hardwareSpecsLbl->SetFont(Theme::GetFont(8, false));
        m_hardwareSpecsLbl->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_hardwareSpecsLbl->SetBackgroundColour(host->GetBackgroundColour());
        m_hardwareSpecsLbl->Wrap(host->FromDIP(600));
        hwSec->AddFullRow(m_hardwareSpecsLbl, 2);
        m_page.Place(hwSec);
    }

    void GraphicsPreferencesTab::BuildPreviewSection()
    {
        auto* cursorSec = m_page.AddSection("Palette & Brush Preview");
        m_iconBgChoice = MakeChoice(cursorSec->Host());
        m_iconBgChoice->Append("Black background");
        m_iconBgChoice->Append("Gray background");
        m_iconBgChoice->Append("White background");
        cursorSec->AddFormRow(
            "Icon Background:", m_iconBgChoice, true, "Background color rendered behind item and brush preview sprites in palettes."
        );
        m_cursorOutlineChk = AddCheckBoxRow(
            cursorSec, "Show tile outline in brush preview",
            "Draws a thin outline border around the active brush footprint cursor on the map viewport."
        );
        m_page.Place(cursorSec);
    }

    void GraphicsPreferencesTab::BuildOverlaySection()
    {
        auto* zoneSec = m_page.AddSection("Zone & Overlay Appearance");
        m_zoneBordersEnabledChk = AddCheckBoxRow(
            zoneSec, "Draw outer 2px borders around zones, blocking tiles, and spawns",
            "Enables crisp 2px outer perimeter borders on zone tiles, blocking tiles, spawn zones, and houses."
        );
        m_overlayRows.reserve(kOverlayRowSpecs.size());
        for (const OverlayRowSpec& spec : kOverlayRowSpecs) {
            m_overlayRows.emplace_back(*zoneSec, spec.label, spec.tip);
        }
        m_resetOverlaysBtn = new wxButton(zoneSec->Host(), wxID_ANY, "Reset Overlays to Defaults");
        m_resetOverlaysBtn->SetMinSize(wxSize(-1, zoneSec->Host()->FromDIP(28)));
        m_resetOverlaysBtn->SetToolTip("Restore Zone Border, Zone washes, Blocking, Spawn, and House overlays to factory defaults.");
        ApplyThemeButtonStyle(m_resetOverlaysBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        m_resetOverlaysBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ResetOverlaysToDefaults(); });
        zoneSec->AddFormRow("", m_resetOverlaysBtn, false);
        m_page.Place(zoneSec);
    }

    void GraphicsPreferencesTab::BuildScreenshotSection()
    {
        auto* ssSec = m_page.AddSection("Screenshots");
        m_screenshotDirRow = new PathPickerRow(ssSec->Host(), true);
        m_screenshotDirRow->SetHint("Default editor screenshots folder");
        ssSec->AddFormRow("Directory:", m_screenshotDirRow, true, "Destination directory where captured map screenshots (F10) are saved.");

        m_screenshotFormatChoice = MakeChoice(ssSec->Host());
        m_screenshotFormatChoice->Append("PNG");
        m_screenshotFormatChoice->Append("JPG");
        m_screenshotFormatChoice->Append("BMP");
        m_screenshotFormatChoice->Append("TGA");
        ssSec->AddFormRow("Format:", m_screenshotFormatChoice, true, "Image file format used when capturing viewport screenshots (F10).");
        m_page.Place(ssSec);
    }

    wxWindow* GraphicsPreferencesTab::Page() const noexcept
    {
        return m_page.Window();
    }

    void GraphicsPreferencesTab::Populate(const PreferenceDraft& draft)
    {
        m_floorVisModeChoice->SetSelection(std::clamp(draft.floorVisibilityMode, 0, 1));
        m_higherFloorShadeSlider->SetValue(std::clamp(draft.higherFloorShading, 0, 100));
        UpdateHigherFloorShadeLabel();

        m_vsyncChoice->SetSelection(std::clamp(draft.vsyncMode, 0, 2));
        m_antiAliasingChk->SetValue(draft.antiAliasing);
        m_hideItemsZoomedChk->SetValue(draft.hideItemsWhenZoomed);
        m_showFpsChk->SetValue(draft.showFpsCounter);
        m_hardwareProfileChoice->SetSelection(std::clamp(draft.hardwareProfileMode, 0, 3));
        m_cursorOutlineChk->SetValue(draft.overlays.cursorShowOutline);

        if (draft.iconBackground == 255) {
            m_iconBgChoice->SetSelection(2);
        } else if (draft.iconBackground == 88) {
            m_iconBgChoice->SetSelection(1);
        } else {
            m_iconBgChoice->SetSelection(0);
        }

        m_zoneBordersEnabledChk->SetValue(draft.overlays.zoneBordersEnabled);
        for (size_t i = 0; i < kOverlayRowSpecs.size(); ++i) {
            m_overlayRows[i].Set(draft.overlays.*(kOverlayRowSpecs[i].member));
        }

        m_screenshotDirRow->SetPath(wxstr(draft.screenshotDirectory));
        const int ssIdx = (draft.screenshotFormat == "jpg") ? 1
            : (draft.screenshotFormat == "bmp")             ? 2
            : (draft.screenshotFormat == "tga")             ? 3
                                                            : 0;
        m_screenshotFormatChoice->SetSelection(ssIdx);
    }

    void GraphicsPreferencesTab::ReadInto(PreferenceDraft& draft) const
    {
        draft.floorVisibilityMode = static_cast<int>(SanitizeFloorVisibilityMode(m_floorVisModeChoice->GetSelection()));
        draft.higherFloorShading = m_higherFloorShadeSlider->GetValue();

        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(m_vsyncChoice->GetSelection()));
        draft.antiAliasing = m_antiAliasingChk->GetValue();
        draft.hideItemsWhenZoomed = m_hideItemsZoomedChk->GetValue();
        draft.showFpsCounter = m_showFpsChk->GetValue();
        draft.hardwareProfileMode = std::clamp(m_hardwareProfileChoice->GetSelection(), 0, 3);
        draft.iconBackground = (m_iconBgChoice->GetSelection() == 2) ? 255 : (m_iconBgChoice->GetSelection() == 1) ? 88 : 0;

        draft.overlays.cursorShowOutline = m_cursorOutlineChk->GetValue();
        draft.overlays.zoneBordersEnabled = m_zoneBordersEnabledChk->GetValue();
        for (size_t i = 0; i < kOverlayRowSpecs.size(); ++i) {
            draft.overlays.*(kOverlayRowSpecs[i].member) = m_overlayRows[i].Read();
        }

        draft.screenshotDirectory = rme::app::preferences::NormalizeScreenshotDirectory(nstr(m_screenshotDirRow->GetPath()));
        draft.screenshotFormat = rme::app::preferences::NormalizeScreenshotFormat(nstr(m_screenshotFormatChoice->GetStringSelection()));
    }

    void GraphicsPreferencesTab::RefreshTheme()
    {
        m_page.RefreshTheme();
        for (OverlayColorRow& row : m_overlayRows) {
            row.RefreshTheme();
        }
        m_screenshotDirRow->RefreshTheme();
        m_hardwareSpecsLbl->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_hardwareSpecsLbl->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        ApplyThemeButtonStyle(m_resetOverlaysBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
    }

    void GraphicsPreferencesTab::OnSaved(const PreferenceDraft& saved)
    {
        for (size_t i = 0; i < kOverlayRowSpecs.size(); ++i) {
            m_overlayRows[i].MarkSaved((saved.overlays.*(kOverlayRowSpecs[i].member)).a);
        }
    }

    void GraphicsPreferencesTab::ResetOverlaysToDefaults()
    {
        const auto& defaults = rme::app::preferences::kOverlayDefaults;
        m_zoneBordersEnabledChk->SetValue(defaults.zoneBordersEnabled);
        for (size_t i = 0; i < kOverlayRowSpecs.size(); ++i) {
            m_overlayRows[i].Set(defaults.*(kOverlayRowSpecs[i].member));
        }
    }

    void GraphicsPreferencesTab::UpdateHigherFloorShadeLabel()
    {
        m_higherFloorShadeLbl->SetLabelText(wxstr(std::format("{}%", m_higherFloorShadeSlider->GetValue())));
    }

} // namespace rme::ui::dialogs
