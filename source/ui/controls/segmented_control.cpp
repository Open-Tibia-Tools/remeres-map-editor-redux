// SPDX-License-Identifier: MIT
#include "ui/controls/segmented_control.h"

#include <algorithm>
#include <array>

#include <wx/dcbuffer.h>

#include "ui/controls/themed_button.h"
#include "ui/theme.h"

namespace rme::ui::controls {

    wxDEFINE_EVENT(EVT_SEGMENTED_CONTROL_CHANGED, wxCommandEvent);

    SegmentedControl::SegmentedControl(wxWindow* parent, wxWindowID id) :
        wxControl(parent, id, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
#ifdef __WXMSW__
        SetDoubleBuffered(true);
#endif
        SetBackgroundColour(parent ? parent->GetBackgroundColour() : Theme::Get(Theme::Role::Surface));
        SetFont(Theme::GetFont(9, true));

        Bind(wxEVT_PAINT, &SegmentedControl::OnPaint, this);
        Bind(wxEVT_LEFT_DOWN, &SegmentedControl::OnMouse, this);
        Bind(wxEVT_MOTION, &SegmentedControl::OnMouse, this);
        Bind(wxEVT_LEAVE_WINDOW, &SegmentedControl::OnMouse, this);
        Bind(wxEVT_KEY_DOWN, &SegmentedControl::OnKeyDown, this);
    }

    void SegmentedControl::AddItem(const wxString& label, bool enabled)
    {
        m_segments.push_back(Segment {.label = label, .enabled = enabled});
        if (!m_currentIndex.has_value() && enabled) {
            m_currentIndex = static_cast<int>(m_segments.size()) - 1;
        }
        const wxSize best = DoGetBestClientSize();
        SetMinSize(best);
        InvalidateBestSize();
        Refresh();
    }

    void SegmentedControl::SetCurrentIndex(int index, bool emitEvent)
    {
        if (index < 0 || index >= static_cast<int>(m_segments.size())) {
            return;
        }
        if (!m_segments[index].enabled) {
            return;
        }
        if (m_currentIndex == index) {
            return;
        }
        m_currentIndex = index;
        Refresh();

        if (emitEvent) {
            wxCommandEvent evt(EVT_SEGMENTED_CONTROL_CHANGED, GetId());
            evt.SetEventObject(this);
            evt.SetInt(*m_currentIndex);
            evt.SetString(m_segments[*m_currentIndex].label);
            ProcessWindowEvent(evt);
        }
    }

    void SegmentedControl::SetItemEnabled(int index, bool enabled)
    {
        if (index < 0 || index >= static_cast<int>(m_segments.size())) {
            return;
        }
        m_segments[index].enabled = enabled;
        Refresh();
    }

    bool SegmentedControl::IsItemEnabled(int index) const noexcept
    {
        if (index < 0 || index >= static_cast<int>(m_segments.size())) {
            return false;
        }
        return m_segments[index].enabled;
    }

    void SegmentedControl::RefreshTheme()
    {
        if (auto* parent = GetParent()) {
            SetBackgroundColour(parent->GetBackgroundColour());
        }
        Refresh();
    }

    wxSize SegmentedControl::DoGetBestClientSize() const
    {
        wxClientDC dc(const_cast<SegmentedControl*>(this));
        dc.SetFont(GetFont());
        int totalWidth = FromDIP(6);
        for (const auto& seg : m_segments) {
            const wxSize ext = dc.GetTextExtent(seg.label);
            totalWidth += std::max(ext.GetWidth() + FromDIP(22), FromDIP(54));
        }
        return wxSize(std::max(totalWidth, FromDIP(220)), FromDIP(28));
    }

    wxRect SegmentedControl::SegmentRect(int index) const
    {
        const wxSize sz = GetClientSize();
        if (m_segments.empty() || sz.GetWidth() <= 0 || sz.GetHeight() <= 0) {
            return {};
        }
        const int pad = FromDIP(3);
        const int innerW = std::max(1, sz.GetWidth() - pad * 2);
        const int count = static_cast<int>(m_segments.size());
        const int segW = innerW / count;
        const int x = pad + index * segW;
        const int w = (index == count - 1) ? (sz.GetWidth() - pad - x) : segW;
        return wxRect(x, pad, w, std::max(1, sz.GetHeight() - pad * 2));
    }

    std::optional<int> SegmentedControl::HitTestSegment(int x) const
    {
        for (int i = 0; i < static_cast<int>(m_segments.size()); ++i) {
            if (SegmentRect(i).Contains(x, GetClientSize().GetHeight() / 2)) {
                return i;
            }
        }
        return std::nullopt;
    }

    void SegmentedControl::OnMouse(wxMouseEvent& event)
    {
        if (event.Leaving()) {
            if (m_hoverIndex.has_value()) {
                m_hoverIndex.reset();
                Refresh();
            }
            return;
        }

        const std::optional<int> hit = HitTestSegment(event.GetX());
        if (event.Moving()) {
            const std::optional<int> nextHover = (hit.has_value() && m_segments[*hit].enabled) ? hit : std::nullopt;
            if (nextHover != m_hoverIndex) {
                m_hoverIndex = nextHover;
                SetCursor(wxCursor(nextHover.has_value() ? wxCURSOR_HAND : wxCURSOR_ARROW));
                Refresh();
            }
            return;
        }

        if (event.LeftDown()) {
            SetFocus();
            if (hit.has_value() && m_segments[*hit].enabled) {
                SetCurrentIndex(*hit, true);
            }
        }
    }

    void SegmentedControl::OnKeyDown(wxKeyEvent& event)
    {
        if (m_segments.empty()) {
            event.Skip();
            return;
        }
        const int count = static_cast<int>(m_segments.size());
        int delta = 0;
        if (event.GetKeyCode() == WXK_LEFT) {
            delta = -1;
        } else if (event.GetKeyCode() == WXK_RIGHT) {
            delta = 1;
        } else {
            event.Skip();
            return;
        }

        int idx = m_currentIndex.value_or(0);
        for (int step = 0; step < count; ++step) {
            idx = (idx + delta + count) % count;
            if (m_segments[idx].enabled) {
                SetCurrentIndex(idx, true);
                return;
            }
        }
    }

    void SegmentedControl::OnPaint(wxPaintEvent& WXUNUSED(event))
    {
        wxAutoBufferedPaintDC dc(this);
        if (auto* parent = GetParent()) {
            dc.SetBackground(wxBrush(parent->GetBackgroundColour()));
        } else {
            dc.SetBackground(wxBrush(Theme::Get(Theme::Role::RaisedSurface)));
        }
        dc.Clear();

        const wxRect outer = GetClientRect().Deflate(1);
        dc.SetPen(wxPen(Theme::Get(Theme::Role::Border)));
        dc.SetBrush(wxBrush(Theme::Get(Theme::Role::Background)));
        dc.DrawRoundedRectangle(outer, FromDIP(6));

        const wxColour accent = Theme::Get(Theme::Role::Accent);
        const wxColour hoverBg = Theme::Get(Theme::Role::SecondaryButtonHover);
        const wxColour normalText = Theme::Get(Theme::Role::Text);
        const wxColour subtleText = Theme::Get(Theme::Role::TextSubtle);

        const std::array<ThemeRgb, 2> textCandidates {
            ToThemeRgb(Theme::Get(Theme::Role::TextOnAccent)),
            ToThemeRgb(Theme::Get(Theme::Role::Text)),
        };
        const ThemeRgb activeTextRgb = PickBestContrastCandidate(ToThemeRgb(accent), textCandidates);
        const wxColour activeText(activeTextRgb.r, activeTextRgb.g, activeTextRgb.b);

        dc.SetFont(GetFont());
        for (int i = 0; i < static_cast<int>(m_segments.size()); ++i) {
            const wxRect r = SegmentRect(i);
            const bool isActive = (m_currentIndex.has_value() && i == *m_currentIndex);
            const bool isHovered = (!isActive && m_hoverIndex.has_value() && i == *m_hoverIndex && m_segments[i].enabled);

            if (isActive) {
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(m_segments[i].enabled ? accent : Theme::Get(Theme::Role::ButtonDisabled)));
                dc.DrawRoundedRectangle(r, FromDIP(4));
                dc.SetTextForeground(m_segments[i].enabled ? activeText : subtleText);
            } else if (isHovered) {
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(hoverBg));
                dc.DrawRoundedRectangle(r, FromDIP(4));
                dc.SetTextForeground(normalText);
            } else {
                dc.SetTextForeground(m_segments[i].enabled ? normalText : subtleText);
            }

            dc.DrawLabel(m_segments[i].label, r, wxALIGN_CENTER);
        }
    }

} // namespace rme::ui::controls
