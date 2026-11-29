// SPDX-License-Identifier: MIT
#include "ui/controls/color_swatch_button.h"

#include <algorithm>
#include <format>
#include <memory>

#include <wx/colordlg.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>

#include "ui/theme.h"
#include "util/common.h"

namespace rme::ui::controls {

    ColorSwatchButton::ColorSwatchButton(wxWindow* parent, wxWindowID id) :
        wxControl(parent, id, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxFULL_REPAINT_ON_RESIZE)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
#ifdef __WXMSW__
        SetDoubleBuffered(true);
#endif
        SetFont(Theme::GetMonospaceFont(9, false));
        SetCursor(wxCursor(wxCURSOR_HAND));
        SetMinSize(FromDIP(wxSize(222, 28)));

        Bind(wxEVT_PAINT, &ColorSwatchButton::OnPaint, this);
        Bind(wxEVT_ENTER_WINDOW, &ColorSwatchButton::OnMouse, this);
        Bind(wxEVT_LEAVE_WINDOW, &ColorSwatchButton::OnMouse, this);
        Bind(wxEVT_LEFT_DOWN, &ColorSwatchButton::OnMouse, this);
        Bind(wxEVT_LEFT_UP, &ColorSwatchButton::OnMouse, this);
        Bind(wxEVT_KEY_DOWN, &ColorSwatchButton::OnKeyDown, this);
    }

    void ColorSwatchButton::SetRgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        m_r = r;
        m_g = g;
        m_b = b;
        m_a = a;
        Refresh();
    }

    void ColorSwatchButton::SetAlpha(uint8_t a)
    {
        if (m_a != a) {
            m_a = a;
            Refresh();
        }
    }

    void ColorSwatchButton::RefreshTheme()
    {
        if (auto* parent = GetParent()) {
            SetBackgroundColour(parent->GetBackgroundColour());
        }
        Refresh();
    }

    wxSize ColorSwatchButton::DoGetBestClientSize() const
    {
        return FromDIP(wxSize(222, 28));
    }

    void ColorSwatchButton::OpenColorPicker()
    {
        wxColourData data;
        data.SetChooseFull(true);
        data.SetColour(wxColour(m_r, m_g, m_b, m_a));
        wxColourDialog dlg(this, &data);
        if (dlg.ShowModal() == wxID_OK) {
            const wxColour chosen = dlg.GetColourData().GetColour();
            m_r = chosen.Red();
            m_g = chosen.Green();
            m_b = chosen.Blue();
            Refresh();

            wxCommandEvent evt(wxEVT_BUTTON, GetId());
            evt.SetEventObject(this);
            ProcessWindowEvent(evt);
        }
    }

    void ColorSwatchButton::OnKeyDown(wxKeyEvent& event)
    {
        const int code = event.GetKeyCode();
        if (code == WXK_SPACE || code == WXK_RETURN || code == WXK_NUMPAD_ENTER) {
            OpenColorPicker();
            return;
        }
        event.Skip();
    }

    void ColorSwatchButton::OnMouse(wxMouseEvent& event)
    {
        if (event.Entering()) {
            m_hovered = true;
            Refresh();
        } else if (event.Leaving()) {
            m_hovered = false;
            m_pressed = false;
            Refresh();
        } else if (event.LeftDown()) {
            SetFocus();
            m_pressed = true;
            Refresh();
        } else if (event.LeftUp()) {
            const bool wasPressed = m_pressed;
            m_pressed = false;
            Refresh();
            if (wasPressed) {
                OpenColorPicker();
            }
        }
    }

    void ColorSwatchButton::OnPaint(wxPaintEvent& WXUNUSED(event))
    {
        wxAutoBufferedPaintDC dc(this);
        if (auto* parent = GetParent()) {
            dc.SetBackground(wxBrush(parent->GetBackgroundColour()));
        } else {
            dc.SetBackground(wxBrush(Theme::Get(Theme::Role::RaisedSurface)));
        }
        dc.Clear();

        const wxRect rect = GetClientRect().Deflate(1);
        const wxColour bg = m_hovered ? Theme::Get(Theme::Role::SecondaryButtonHover) : Theme::Get(Theme::Role::SecondaryButton);
        dc.SetPen(wxPen(Theme::Get(Theme::Role::Border)));
        dc.SetBrush(wxBrush(bg));
        dc.DrawRoundedRectangle(rect, FromDIP(5));

        const int swW = FromDIP(22);
        const int swH = FromDIP(16);
        const int swX = rect.GetX() + FromDIP(8);
        const int swY = rect.GetY() + (rect.GetHeight() - swH) / 2;

        // Checkerboard backdrop for alpha preview
        const wxColour chkLight = Theme::Get(Theme::Role::Surface);
        const wxColour chkDark = Theme::Get(Theme::Role::Border);
        const int tile = std::max(2, FromDIP(4));
        for (int x = 0; x < swW; x += tile) {
            for (int y = 0; y < swH; y += tile) {
                const bool darkTile = ((x / tile) + (y / tile)) % 2 == 0;
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(darkTile ? chkDark : chkLight));
                dc.DrawRectangle(swX + x, swY + y, std::min(tile, swW - x), std::min(tile, swH - y));
            }
        }

        if (std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc)); gc) {
            gc->SetBrush(wxBrush(wxColour(m_r, m_g, m_b, m_a)));
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->DrawRectangle(swX, swY, swW, swH);
        } else {
            dc.SetBrush(wxBrush(wxColour(m_r, m_g, m_b)));
            dc.DrawRectangle(swX, swY, swW, swH);
        }

        dc.SetPen(wxPen(Theme::Get(Theme::Role::Border)));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawRectangle(swX, swY, swW, swH);

        const wxString text = wxstr(std::format("rgba({}, {}, {}, {})", m_r, m_g, m_b, m_a));
        dc.SetFont(GetFont());
        dc.SetTextForeground(Theme::Get(Theme::Role::Text));
        const wxRect textRect(
            swX + swW + FromDIP(8), rect.GetY(), std::max(1, rect.GetRight() - (swX + swW + FromDIP(12))), rect.GetHeight()
        );
        dc.DrawLabel(text, textRect, wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL);
    }

} // namespace rme::ui::controls
