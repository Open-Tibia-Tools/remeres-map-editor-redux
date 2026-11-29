// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_overlay_row.h"

#include <algorithm>

#include <wx/choice.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

#include "app/preferences/preferences_model.h"
#include "ui/controls/color_swatch_button.h"
#include "ui/controls/section_box.h"
#include "ui/dialogs/preferences/preferences_widgets.h"
#include "ui/theme.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::RgbaBlendDefault;
    using rme::ui::controls::ColorSwatchButton;
    using rme::ui::controls::SectionBox;

    OverlayColorRow::OverlayColorRow(SectionBox& section, const wxString& label, const wxString& tooltip)
    {
        auto* host = section.Host();
        auto* sizer = new wxBoxSizer(wxHORIZONTAL);

        m_swatch = new ColorSwatchButton(host);
        if (!tooltip.IsEmpty()) {
            m_swatch->SetToolTip(tooltip + " Click to choose RGB color.");
        }
        sizer->Add(m_swatch, wxSizerFlags().CenterVertical().Border(wxRIGHT, host->FromDIP(10)));

        m_opacityLabel = new wxStaticText(host, wxID_ANY, "Opacity:");
        m_opacityLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_opacityLabel->SetBackgroundColour(host->GetBackgroundColour());
        sizer->Add(m_opacityLabel, wxSizerFlags().CenterVertical().Border(wxRIGHT, host->FromDIP(4)));

        m_opacitySpin = new wxSpinCtrl(host, wxID_ANY, "50", wxDefaultPosition, host->FromDIP(wxSize(68, 28)), wxSP_ARROW_KEYS, 0, 100);
        m_opacitySpin->SetMinSize(host->FromDIP(wxSize(68, 28)));
        m_opacitySpin->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_opacitySpin->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_opacitySpin->SetToolTip("Overlay opacity percentage (0% = invisible, 100% = solid).");
        sizer->Add(m_opacitySpin, wxSizerFlags().CenterVertical().Border(wxRIGHT, host->FromDIP(3)));

        m_pctLabel = new wxStaticText(host, wxID_ANY, "%");
        m_pctLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_pctLabel->SetBackgroundColour(host->GetBackgroundColour());
        sizer->Add(m_pctLabel, wxSizerFlags().CenterVertical().Border(wxRIGHT, host->FromDIP(10)));

        m_modeLabel = new wxStaticText(host, wxID_ANY, "Mode:");
        m_modeLabel->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_modeLabel->SetBackgroundColour(host->GetBackgroundColour());
        sizer->Add(m_modeLabel, wxSizerFlags().CenterVertical().Border(wxRIGHT, host->FromDIP(4)));

        m_blendChoice = MakeChoice(host);
        m_blendChoice->Append("Alpha Blend");
        m_blendChoice->Append("Multiplicative");
        m_blendChoice->SetMinSize(host->FromDIP(wxSize(145, 28)));
        m_blendChoice->SetToolTip(
            "Alpha Blend paints translucent color on top; Multiplicative tints/darkens underlying map colors for better terrain visibility."
        );
        sizer->Add(m_blendChoice, wxSizerFlags().CenterVertical());

        m_opacitySpin->Bind(wxEVT_SPINCTRL, [sw = m_swatch](wxSpinEvent& e) {
            sw->SetAlpha(static_cast<uint8_t>(rme::app::preferences::OpacityPercentToAlpha(e.GetInt())));
        });

        section.AddFormSizerRow(label, sizer, false, tooltip);
    }

    void OverlayColorRow::Set(const RgbaBlendDefault& value)
    {
        m_swatch->SetRgba(value.r, value.g, value.b, value.a);
        m_loadedAlpha = value.a;
        m_opacitySpin->SetValue(rme::app::preferences::AlphaToOpacityPercent(value.a));
        m_blendChoice->SetSelection(std::clamp(value.blendMode, 0, 1));
    }

    RgbaBlendDefault OverlayColorRow::Read() const
    {
        const wxColour rgb = m_swatch->GetRgb();
        return RgbaBlendDefault {
            .r = rgb.Red(),
            .g = rgb.Green(),
            .b = rgb.Blue(),
            .a = rme::app::preferences::ResolveOverlayAlpha(m_opacitySpin->GetValue(), m_loadedAlpha),
            .blendMode = std::clamp(m_blendChoice->GetSelection(), 0, 1),
        };
    }

    void OverlayColorRow::MarkSaved(uint8_t alpha) noexcept
    {
        m_loadedAlpha = alpha;
    }

    void OverlayColorRow::RefreshTheme()
    {
        const wxColour surf = Theme::Get(Theme::Role::Surface);
        const wxColour inputBg = Theme::Get(Theme::Role::Background);
        const wxColour text = Theme::Get(Theme::Role::Text);
        const wxColour subtle = Theme::Get(Theme::Role::TextSubtle);

        m_swatch->RefreshTheme();
        m_opacitySpin->SetBackgroundColour(inputBg);
        m_opacitySpin->SetForegroundColour(text);
        m_opacitySpin->Refresh();
        m_blendChoice->SetBackgroundColour(inputBg);
        m_blendChoice->SetForegroundColour(text);
        m_blendChoice->Refresh();
        for (auto* lbl : {m_opacityLabel, m_pctLabel, m_modeLabel}) {
            lbl->SetForegroundColour(subtle);
            lbl->SetBackgroundColour(surf);
            lbl->Refresh();
        }
    }

} // namespace rme::ui::dialogs
