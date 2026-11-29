// SPDX-License-Identifier: MIT
#pragma once

#include <wx/panel.h>
#include <wx/stattext.h>

namespace rme::ui::controls {

    enum class StatusSeverity {
        Success,
        Warning,
        Error,
    };

    /// Compact footer status badge (colored semantic dot/icon + medium status message).
    class StatusBadge : public wxPanel {
    public:
        explicit StatusBadge(wxWindow* parent);

        void SetStatus(const wxString& message, StatusSeverity severity);
        void RefreshTheme();

    private:
        void OnBadgePaint(wxPaintEvent& event);

        StatusSeverity m_severity = StatusSeverity::Success;
        wxPanel* m_dot = nullptr;
        wxStaticText* m_label = nullptr;
    };

} // namespace rme::ui::controls
