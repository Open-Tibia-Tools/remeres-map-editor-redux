// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_interface_tab.h"

#include <algorithm>
#include <format>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/stattext.h>

#include "app/preferences/preferences_model.h"
#include "ui/controls/section_box.h"
#include "ui/theme.h"
#include "util/common.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::PreferenceDraft;

    InterfacePreferencesTab::InterfacePreferencesTab(wxWindow* parent) :
        m_page(parent)
    {
        BuildMouseSection();
        BuildAppearanceSection();
        m_page.Finish();
    }

    void InterfacePreferencesTab::BuildMouseSection()
    {
        auto* mouseSec = m_page.AddSection("Navigation & Mouse Controls");
        auto* host = mouseSec->Host();
        m_switchMouseButtonsChk = AddCheckBoxRow(
            mouseSec, "Switch mouse buttons (swap middle and right click)",
            "Swaps Middle and Right mouse buttons for viewport panning and tile context menus."
        );
        m_doubleClickPropsChk = AddCheckBoxRow(
            mouseSec, "Double click opens item / tile properties",
            "Opens the Tile or Item Properties window when double-clicking a tile on the map canvas."
        );
        m_invertScrollChk = AddCheckBoxRow(
            mouseSec, "Invert map drag direction (RTS-style)", "Reverses mouse drag scrolling direction when panning the map viewport."
        );

        auto* scrollRow = new wxBoxSizer(wxHORIZONTAL);
        m_scrollSpeedSlider = new wxSlider(host, wxID_ANY, 35, 1, 100);
        m_scrollSpeedSlider->SetMinSize(host->FromDIP(wxSize(180, 26)));
        scrollRow->Add(m_scrollSpeedSlider, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, host->FromDIP(8)));
        m_scrollSpeedLbl = new wxStaticText(host, wxID_ANY, "3.5x", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxST_NO_AUTORESIZE);
        m_scrollSpeedLbl->SetMinSize(wxSize(host->FromDIP(46), -1));
        m_scrollSpeedLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_scrollSpeedLbl->SetBackgroundColour(host->GetBackgroundColour());
        scrollRow->Add(m_scrollSpeedLbl, wxSizerFlags().CenterVertical());
        mouseSec->AddFormSizerRow(
            "Scroll Speed:", scrollRow, true,
            "Multiplier controlling how fast the map viewport pans when dragging or using scrollbars (0.1x to 10.0x)."
        );

        auto* zoomRow = new wxBoxSizer(wxHORIZONTAL);
        m_zoomSpeedSlider = new wxSlider(host, wxID_ANY, 14, 1, 100);
        m_zoomSpeedSlider->SetMinSize(host->FromDIP(wxSize(180, 26)));
        zoomRow->Add(m_zoomSpeedSlider, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, host->FromDIP(8)));
        m_zoomSpeedLbl = new wxStaticText(host, wxID_ANY, "1.4x", wxDefaultPosition, wxDefaultSize, wxALIGN_RIGHT | wxST_NO_AUTORESIZE);
        m_zoomSpeedLbl->SetMinSize(wxSize(host->FromDIP(46), -1));
        m_zoomSpeedLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_zoomSpeedLbl->SetBackgroundColour(host->GetBackgroundColour());
        zoomRow->Add(m_zoomSpeedLbl, wxSizerFlags().CenterVertical());
        mouseSec->AddFormSizerRow(
            "Zoom Speed:", zoomRow, true, "Multiplier controlling mouse-wheel zoom speed on the map viewport (0.1x to 10.0x)."
        );

        m_scrollSpeedSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) { UpdateSpeedLabels(); });
        m_zoomSpeedSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) { UpdateSpeedLabels(); });
        m_page.Place(mouseSec);
    }

    void InterfacePreferencesTab::BuildAppearanceSection()
    {
        auto* styleSec = m_page.AddSection("Palettes & Appearance");
        m_paletteStyleChoice = MakeChoice(styleSec->Host());
        m_paletteStyleChoice->Append("32x32 px (Standard)");
        m_paletteStyleChoice->Append("64x64 px (Large)");
        m_paletteStyleChoice->Append("128x128 px (Extra Large)");
        m_paletteStyleChoice->Append("List style");
        styleSec->AddFormRow(
            "Palette Icon Size:", m_paletteStyleChoice, true, "Icon grid tile size or compact list mode used in brush palettes."
        );
        m_themeChoice = MakeChoice(styleSec->Host());
        m_themeChoice->Append("System Default");
        m_themeChoice->Append("Dark Theme");
        m_themeChoice->Append("Light Theme");
        styleSec->AddFormRow("Theme:", m_themeChoice, true, "Application UI color scheme (System Default, Dark Theme, or Light Theme).");
        m_largeContainerIconsChk = AddCheckBoxRow(
            styleSec, "Large container view icons",
            "Renders 32x32 item slots instead of compact 16x16 slots inside Container Properties windows."
        );
        m_page.Place(styleSec);
    }

    wxWindow* InterfacePreferencesTab::Page() const noexcept
    {
        return m_page.Window();
    }

    void InterfacePreferencesTab::Populate(const PreferenceDraft& draft)
    {
        m_switchMouseButtonsChk->SetValue(draft.switchMouseButtons);
        m_doubleClickPropsChk->SetValue(draft.doubleClickProperties);
        m_invertScrollChk->SetValue(draft.invertScroll);
        m_scrollSpeedSlider->SetRange(1, std::max(100, draft.scrollSpeedSlider));
        m_scrollSpeedSlider->SetValue(std::max(1, draft.scrollSpeedSlider));
        m_zoomSpeedSlider->SetRange(1, std::max(100, draft.zoomSpeedSlider));
        m_zoomSpeedSlider->SetValue(std::max(1, draft.zoomSpeedSlider));
        UpdateSpeedLabels();
        m_loadedPaletteStyle = draft.paletteDynamicStyle;
        m_paletteStyleChoice->SetSelection(rme::app::preferences::PaletteStyleSelectionIndex(draft.paletteDynamicStyle));
        m_themeChoice->SetSelection(std::clamp(draft.theme, 0, 2));
        m_largeContainerIconsChk->SetValue(draft.largeContainerIcons);
    }

    void InterfacePreferencesTab::ReadInto(PreferenceDraft& draft) const
    {
        draft.switchMouseButtons = m_switchMouseButtonsChk->GetValue();
        draft.doubleClickProperties = m_doubleClickPropsChk->GetValue();
        draft.invertScroll = m_invertScrollChk->GetValue();
        draft.scrollSpeedSlider = m_scrollSpeedSlider->GetValue();
        draft.zoomSpeedSlider = m_zoomSpeedSlider->GetValue();
        draft.paletteDynamicStyle
            = rme::app::preferences::ResolvePaletteStyleSelection(m_paletteStyleChoice->GetSelection(), m_loadedPaletteStyle);
        draft.theme = std::clamp(m_themeChoice->GetSelection(), 0, 2);
        draft.largeContainerIcons = m_largeContainerIconsChk->GetValue();
    }

    void InterfacePreferencesTab::RefreshTheme()
    {
        m_page.RefreshTheme();
    }

    void InterfacePreferencesTab::OnSaved(const PreferenceDraft& saved)
    {
        m_loadedPaletteStyle = saved.paletteDynamicStyle;
    }

    void InterfacePreferencesTab::UpdateSpeedLabels()
    {
        m_scrollSpeedLbl->SetLabelText(wxstr(std::format("{:.1f}x", m_scrollSpeedSlider->GetValue() / 10.0)));
        m_zoomSpeedLbl->SetLabelText(wxstr(std::format("{:.1f}x", m_zoomSpeedSlider->GetValue() / 10.0)));
    }

} // namespace rme::ui::dialogs
