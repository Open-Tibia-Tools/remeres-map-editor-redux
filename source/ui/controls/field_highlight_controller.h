// SPDX-License-Identifier: MIT
#pragma once

#include <unordered_map>

#include <wx/timer.h>
#include <wx/weakref.h>
#include <wx/window.h>

#include "app/client_config/client_config_types.h"
#include "ui/theme.h"

namespace rme::ui::controls {

    /// Highlight strategy tailored per native wxWidgets control to prevent flicker on choice/checkbox controls.
    enum class HighlightStyle {
        BackgroundTint, ///< Smoothly pulses control background (ideal for wxTextCtrl, buttons).
        BorderFrame, ///< Smoothly pulses a thin wrapper wxPanel frame around native controls (e.g. wxChoice).
        StaticLabelText, ///< Non-animated foreground label accent only (prevents native wxCheckBox flicker).
        AccentPulse, ///< Vivid bright-blue CTA button pulse between PrimaryButton and brighter Accent/AccentHover.
    };

    /// Manages pulsing accent highlights (unsaved/guided) and saved green highlights on wxWidgets inputs.
    class FieldHighlightController : public wxEvtHandler {
    public:
        FieldHighlightController();
        ~FieldHighlightController() override;

        void RegisterDefaultBase(
            wxWindow* widget, Theme::Role baseRole = Theme::Role::Background, HighlightStyle style = HighlightStyle::BackgroundTint
        );
        void SetState(wxWindow* widget, rme::app::client_config::FieldVisualState state);
        void MarkSaved();
        void ClearAll();
        void RefreshTheme();

    private:
        struct Entry {
            wxWeakRef<wxWindow> widget;
            rme::app::client_config::FieldVisualState state = rme::app::client_config::FieldVisualState::None;
            Theme::Role baseRole = Theme::Role::Background;
            HighlightStyle style = HighlightStyle::BackgroundTint;
            bool destroyBound = false;
        };

        void UpdateTimer();
        void PruneExpired();
        void ApplyVisual(Entry& entry, double normalizedWave);
        void OnTimer(wxTimerEvent& event);

        wxTimer m_timer;
        int m_pulseStep = 0;
        std::unordered_map<wxWindow*, Entry> m_entries;
    };

} // namespace rme::ui::controls
