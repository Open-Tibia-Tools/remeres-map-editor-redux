// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

#include <wx/control.h>

namespace rme::ui::controls {

    /// Compact color swatch button displaying a checkerboard RGBA preview and rgba(...) text.
    class ColorSwatchButton : public wxControl {
    public:
        explicit ColorSwatchButton(wxWindow* parent, wxWindowID id = wxID_ANY);

        void SetRgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
        void SetAlpha(uint8_t a);
        [[nodiscard]] wxColour GetRgb() const noexcept
        {
            return wxColour(m_r, m_g, m_b);
        }
        [[nodiscard]] uint8_t GetAlpha() const noexcept
        {
            return m_a;
        }

        void RefreshTheme();

        wxSize DoGetBestClientSize() const override;
        bool AcceptsFocus() const override
        {
            return IsShown() && IsEnabled();
        }

    private:
        void OpenColorPicker();
        void OnPaint(wxPaintEvent& event);
        void OnMouse(wxMouseEvent& event);
        void OnKeyDown(wxKeyEvent& event);

        uint8_t m_r = 0;
        uint8_t m_g = 0;
        uint8_t m_b = 0;
        uint8_t m_a = 255;
        bool m_hovered = false;
        bool m_pressed = false;
    };

} // namespace rme::ui::controls
