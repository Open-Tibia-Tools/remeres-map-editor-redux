// SPDX-License-Identifier: MIT
#pragma once

#include <vector>

#include <wx/control.h>

namespace rme::ui::controls {

    wxDECLARE_EVENT(EVT_SEGMENTED_CONTROL_CHANGED, wxCommandEvent);

    /// Pill-style segmented selector matching Qlementine SegmentedControl.
    class SegmentedControl : public wxControl {
    public:
        explicit SegmentedControl(wxWindow* parent, wxWindowID id = wxID_ANY);

        void AddItem(const wxString& label, bool enabled = true);
        void SetCurrentIndex(int index, bool emitEvent = false);
        [[nodiscard]] int GetCurrentIndex() const noexcept
        {
            return m_currentIndex;
        }
        void SetItemEnabled(int index, bool enabled);
        [[nodiscard]] bool IsItemEnabled(int index) const noexcept;

        void RefreshTheme();

        wxSize DoGetBestClientSize() const override;

    private:
        struct Segment {
            wxString label;
            bool enabled = true;
        };

        void OnPaint(wxPaintEvent& event);
        void OnMouse(wxMouseEvent& event);
        void OnKeyDown(wxKeyEvent& event);
        int HitTestSegment(int x) const;
        wxRect SegmentRect(int index) const;

        std::vector<Segment> m_segments;
        int m_currentIndex = -1;
        int m_hoverIndex = -1;
    };

} // namespace rme::ui::controls
