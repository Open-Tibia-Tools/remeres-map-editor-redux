// SPDX-License-Identifier: MIT
#include "ui/controls/status_badge.h"

#include <algorithm>
#include <array>

#include <wx/dcbuffer.h>
#include <wx/sizer.h>

#include "ui/controls/themed_button.h"
#include "ui/theme.h"

namespace rme::ui::controls {

    StatusBadge::StatusBadge(wxWindow* parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE)
    {
#ifdef __WXMSW__
        SetDoubleBuffered(true);
#endif
        if (parent) {
            SetBackgroundColour(parent->GetBackgroundColour());
        }

        auto* sizer = new wxBoxSizer(wxHORIZONTAL);

        m_dot = new wxPanel(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(16, 16)), wxFULL_REPAINT_ON_RESIZE);
        m_dot->SetBackgroundStyle(wxBG_STYLE_PAINT);
        m_dot->SetMinSize(FromDIP(wxSize(16, 16)));
        m_dot->Bind(wxEVT_PAINT, &StatusBadge::OnBadgePaint, this);
        sizer->Add(m_dot, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

        m_label = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
        m_label->SetFont(Theme::GetFont(9, true));
        m_label->SetMinSize(wxSize(0, -1));
        m_label->SetForegroundColour(Theme::Get(Theme::Role::Text));
        if (parent) {
            m_label->SetBackgroundColour(parent->GetBackgroundColour());
        }
        sizer->Add(m_label, wxSizerFlags(1).CenterVertical());

        SetSizer(sizer);
    }

    void StatusBadge::SetStatus(const wxString& message, StatusSeverity severity)
    {
        m_severity = severity;
        if (m_label) {
            m_label->SetLabelText(message);
        }
        if (m_dot) {
            m_dot->Refresh();
        }
        Layout();
    }

    void StatusBadge::RefreshTheme()
    {
        if (auto* parent = GetParent()) {
            SetBackgroundColour(parent->GetBackgroundColour());
            if (m_label) {
                m_label->SetBackgroundColour(parent->GetBackgroundColour());
            }
        }
        if (m_label) {
            m_label->SetForegroundColour(Theme::Get(Theme::Role::Text));
        }
        if (m_dot) {
            m_dot->Refresh();
        }
    }

    void StatusBadge::OnBadgePaint(wxPaintEvent& WXUNUSED(event))
    {
        wxAutoBufferedPaintDC dc(m_dot);
        dc.SetBackground(wxBrush(GetBackgroundColour()));
        dc.Clear();

        Theme::Role role = Theme::Role::Success;
        if (m_severity == StatusSeverity::Warning) {
            role = Theme::Role::Warning;
        } else if (m_severity == StatusSeverity::Error) {
            role = Theme::Role::Error;
        }

        const wxColour badgeCol = Theme::Get(role);
        const wxSize sz = m_dot->GetClientSize();
        const int d = std::min(sz.GetWidth(), sz.GetHeight()) - 2;
        const int cx = sz.GetWidth() / 2;
        const int cy = sz.GetHeight() / 2;

        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(badgeCol));
        dc.DrawCircle(cx, cy, d / 2);

        const std::array<ThemeRgb, 2> candidates {
            ToThemeRgb(Theme::Get(Theme::Role::TextOnAccent)),
            ToThemeRgb(Theme::Get(Theme::Role::Text)),
        };
        const ThemeRgb best = PickBestContrastCandidate(ToThemeRgb(badgeCol), candidates);
        dc.SetPen(wxPen(wxColour(best.r, best.g, best.b), std::max(1, FromDIP(2))));

        if (m_severity == StatusSeverity::Success) {
            dc.DrawLine(cx - d / 4, cy, cx - 1, cy + d / 4);
            dc.DrawLine(cx - 1, cy + d / 4, cx + d / 3, cy - d / 5);
        } else if (m_severity == StatusSeverity::Warning) {
            dc.DrawLine(cx, cy - d / 4, cx, cy + 1);
            dc.DrawPoint(cx, cy + d / 4);
        } else {
            dc.DrawLine(cx - d / 5, cy - d / 5, cx + d / 5, cy + d / 5);
            dc.DrawLine(cx - d / 5, cy + d / 5, cx + d / 5, cy - d / 5);
        }
    }

} // namespace rme::ui::controls
