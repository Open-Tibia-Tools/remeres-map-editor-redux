// SPDX-License-Identifier: MIT
#include "ui/controls/field_highlight_controller.h"

#include <algorithm>
#include <array>
#include <ranges>

#include "ui/controls/themed_button.h"
#include "ui/theme_contrast.h"

namespace rme::ui::controls {

    namespace {

        wxColour BlendColours(const wxColour& base, const wxColour& overlay, double ratio)
        {
            const ThemeRgb blended = BlendThemeRgb(ToThemeRgb(base), ToThemeRgb(overlay), ratio);
            return wxColour(blended.r, blended.g, blended.b);
        }

        wxColour BrighterAccentTarget()
        {
            const wxColour accent = Theme::Get(Theme::Role::Accent);
            const wxColour hover = Theme::Get(Theme::Role::AccentHover);
            return (ComputeRelativeLuminance(ToThemeRgb(hover)) >= ComputeRelativeLuminance(ToThemeRgb(accent))) ? hover : accent;
        }

    } // namespace

    FieldHighlightController::FieldHighlightController() : m_timer(this)
    {
        Bind(wxEVT_TIMER, &FieldHighlightController::OnTimer, this);
    }

    FieldHighlightController::~FieldHighlightController()
    {
        if (m_timer.IsRunning()) {
            m_timer.Stop();
        }
        ClearAll();
    }

    void FieldHighlightController::RegisterDefaultBase(wxWindow* widget, Theme::Role baseRole, HighlightStyle style)
    {
        if (!widget) {
            return;
        }
        auto& entry = m_entries[widget];
        entry.widget = widget;
        entry.baseRole = baseRole;
        entry.style = style;
        if (!entry.destroyBound) {
            entry.destroyBound = true;
            wxWeakRef<FieldHighlightController> weakSelf(this);
            widget->Bind(wxEVT_DESTROY, [weakSelf, widget](wxWindowDestroyEvent& e) {
                if (e.GetWindow() == widget) {
                    if (auto* self = weakSelf.get()) {
                        self->m_entries.erase(widget);
                        self->UpdateTimer();
                    }
                }
                e.Skip();
            });
        }
    }

    void FieldHighlightController::SetState(wxWindow* widget, rme::app::client_config::FieldVisualState state)
    {
        if (!widget) {
            return;
        }
        auto it = m_entries.find(widget);
        if (it == m_entries.end()) {
            RegisterDefaultBase(widget, Theme::Role::Background);
            it = m_entries.find(widget);
        }
        it->second.widget = widget;
        it->second.state = state;
        ApplyVisual(it->second, 0.88);
        UpdateTimer();
    }

    void FieldHighlightController::MarkSaved()
    {
        PruneExpired();
        for (auto& entry : m_entries | std::views::values) {
            if (!entry.widget) {
                continue;
            }
            if (entry.state == rme::app::client_config::FieldVisualState::UnsavedPulsing
                || entry.state == rme::app::client_config::FieldVisualState::GuidedPulsing) {
                entry.state = rme::app::client_config::FieldVisualState::SavedGreen;
                ApplyVisual(entry, 0.28);
            }
        }
        UpdateTimer();
    }

    void FieldHighlightController::ClearAll()
    {
        if (m_timer.IsRunning()) {
            m_timer.Stop();
        }
        PruneExpired();
        for (auto& entry : m_entries | std::views::values) {
            if (!entry.widget) {
                continue;
            }
            entry.state = rme::app::client_config::FieldVisualState::None;
            ApplyVisual(entry, 0.0);
        }
    }

    void FieldHighlightController::RefreshTheme()
    {
        PruneExpired();
        const double wave = ComputeNormalizedPulseWave(m_pulseStep);
        for (auto& entry : m_entries | std::views::values) {
            if (entry.widget) {
                ApplyVisual(entry, wave);
            }
        }
    }

    void FieldHighlightController::PruneExpired()
    {
        std::erase_if(m_entries, [](const auto& pair) { return !pair.second.widget; });
    }

    void FieldHighlightController::ApplyVisual(Entry& entry, double normalizedWave)
    {
        wxWindow* win = entry.widget.get();
        if (!win) {
            return;
        }

        const wxColour baseBg = Theme::Get(entry.baseRole);
        const double pulseRatio = ComputeFieldPulseRatio(normalizedWave);

        if (entry.style == HighlightStyle::StaticLabelText) {
            const wxColour hostBg = win->GetParent() ? win->GetParent()->GetBackgroundColour() : baseBg;
            wxColour targetFg = Theme::Get(Theme::Role::Text);
            switch (entry.state) {
                case rme::app::client_config::FieldVisualState::GuidedPulsing:
                case rme::app::client_config::FieldVisualState::UnsavedPulsing:
                    targetFg = Theme::Get(Theme::Role::Accent);
                    break;
                case rme::app::client_config::FieldVisualState::SavedGreen:
                    targetFg = Theme::Get(Theme::Role::Success);
                    break;
                case rme::app::client_config::FieldVisualState::None:
                default:
                    targetFg = Theme::Get(Theme::Role::Text);
                    break;
            }
            if (win->GetBackgroundColour() != hostBg) {
                win->SetBackgroundColour(hostBg);
            }
            if (win->GetForegroundColour() != targetFg) {
                win->SetForegroundColour(targetFg);
                win->Refresh();
            }
            return;
        }

        if (entry.style == HighlightStyle::BorderFrame) {
            const double frameRatio = std::clamp(pulseRatio * 2.2, 0.0, 1.0);
            wxColour frameBg = baseBg;
            switch (entry.state) {
                case rme::app::client_config::FieldVisualState::GuidedPulsing:
                case rme::app::client_config::FieldVisualState::UnsavedPulsing:
                    frameBg = BlendColours(baseBg, Theme::Get(Theme::Role::Accent), frameRatio);
                    break;
                case rme::app::client_config::FieldVisualState::SavedGreen:
                    frameBg = BlendColours(baseBg, Theme::Get(Theme::Role::Success), 0.72);
                    break;
                case rme::app::client_config::FieldVisualState::None:
                default:
                    frameBg = baseBg;
                    break;
            }
            if (win->GetBackgroundColour() != frameBg) {
                win->SetBackgroundColour(frameBg);
                win->Refresh();
            }
            return;
        }

        if (entry.style == HighlightStyle::AccentPulse) {
            wxColour targetBg = baseBg;
            switch (entry.state) {
                case rme::app::client_config::FieldVisualState::GuidedPulsing:
                case rme::app::client_config::FieldVisualState::UnsavedPulsing:
                    targetBg = BlendColours(baseBg, BrighterAccentTarget(), ComputeAccentButtonPulseRatio(normalizedWave));
                    break;
                case rme::app::client_config::FieldVisualState::SavedGreen:
                    targetBg = BlendColours(baseBg, Theme::Get(Theme::Role::Success), 0.40);
                    break;
                case rme::app::client_config::FieldVisualState::None:
                default:
                    targetBg = baseBg;
                    break;
            }
            win->SetBackgroundColour(targetBg);
            win->SetForegroundColour(Theme::Get(Theme::Role::TextOnAccent));
            win->Refresh();
            return;
        }

        wxColour targetBg = baseBg;
        switch (entry.state) {
            case rme::app::client_config::FieldVisualState::GuidedPulsing:
            case rme::app::client_config::FieldVisualState::UnsavedPulsing:
                targetBg = BlendColours(baseBg, Theme::Get(Theme::Role::Accent), pulseRatio);
                break;
            case rme::app::client_config::FieldVisualState::SavedGreen:
                targetBg = BlendColours(baseBg, Theme::Get(Theme::Role::Success), 0.28);
                break;
            case rme::app::client_config::FieldVisualState::None:
            default:
                targetBg = baseBg;
                break;
        }

        win->SetBackgroundColour(targetBg);

        const std::array<ThemeRgb, 2> fgCandidates {
            ToThemeRgb(Theme::Get(Theme::Role::Text)),
            ToThemeRgb(Theme::Get(Theme::Role::TextOnAccent)),
        };
        const ThemeRgb bestFg = PickBestContrastCandidate(ToThemeRgb(targetBg), fgCandidates);
        win->SetForegroundColour(wxColour(bestFg.r, bestFg.g, bestFg.b));
        win->Refresh();
    }

    void FieldHighlightController::UpdateTimer()
    {
        PruneExpired();
        bool hasPulsing = false;
        for (const auto& entry : m_entries | std::views::values) {
            if (entry.widget && entry.style != HighlightStyle::StaticLabelText
                && (entry.state == rme::app::client_config::FieldVisualState::UnsavedPulsing
                    || entry.state == rme::app::client_config::FieldVisualState::GuidedPulsing)) {
                hasPulsing = true;
                break;
            }
        }

        if (hasPulsing) {
            if (!m_timer.IsRunning()) {
                m_pulseStep = 0;
                m_timer.Start(55);
            }
        } else if (m_timer.IsRunning()) {
            m_timer.Stop();
        }
    }

    void FieldHighlightController::OnTimer(wxTimerEvent& WXUNUSED(event))
    {
        PruneExpired();
        m_pulseStep = (m_pulseStep + 1) % kPulseWavePeriodSteps;
        const double wave = ComputeNormalizedPulseWave(m_pulseStep);
        for (auto& [w, entry] : m_entries) {
            if (entry.widget && entry.style != HighlightStyle::StaticLabelText
                && (entry.state == rme::app::client_config::FieldVisualState::UnsavedPulsing
                    || entry.state == rme::app::client_config::FieldVisualState::GuidedPulsing)) {
                ApplyVisual(entry, wave);
            }
        }
    }

} // namespace rme::ui::controls
