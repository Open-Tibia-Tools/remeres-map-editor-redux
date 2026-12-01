// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_widgets.h"

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>

#include "ui/controls/choice_wheel_guard.h"
#include "ui/controls/section_box.h"
#include "ui/theme.h"

namespace rme::ui::dialogs {

    using rme::ui::controls::SectionBox;

    wxCheckBox* AddCheckBoxRow(SectionBox* sec, const wxString& label, const wxString& tip)
    {
        auto* chk = new wxCheckBox(sec->Host(), wxID_ANY, wxEmptyString);
        chk->SetLabelText(label);
        chk->SetMinSize(wxSize(-1, sec->Host()->FromDIP(22)));
        chk->SetForegroundColour(Theme::Get(Theme::Role::Text));
        chk->SetBackgroundColour(sec->Host()->GetBackgroundColour());
        if (!tip.IsEmpty()) {
            chk->SetToolTip(tip);
        }
        sec->AddFullRow(chk, 3);
        return chk;
    }

    wxChoice* MakeChoice(wxWindow* parent)
    {
        auto* choice = new wxChoice(parent, wxID_ANY);
        choice->SetMinSize(wxSize(-1, parent->FromDIP(28)));
        choice->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        choice->SetForegroundColour(Theme::Get(Theme::Role::Text));
        rme::ui::controls::DisableMouseWheelOnDropdown(choice);
        return choice;
    }

    wxSpinCtrl* MakeSpin(wxWindow* host, int minV, int maxV, int widthDip)
    {
        auto* sp = new wxSpinCtrl(
            host, wxID_ANY, wxEmptyString, wxDefaultPosition, host->FromDIP(wxSize(widthDip, 28)), wxSP_ARROW_KEYS, minV, maxV
        );
        sp->SetMinSize(host->FromDIP(wxSize(widthDip, 28)));
        sp->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        sp->SetForegroundColour(Theme::Get(Theme::Role::Text));
        return sp;
    }

    PreferencesPage::PreferencesPage(wxWindow* parent) :
        m_scroll(new wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL)),
        m_layout(new wxBoxSizer(wxVERTICAL))
    {
        m_scroll->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        m_scroll->SetScrollRate(0, parent->FromDIP(18));
        m_scroll->Bind(wxEVT_SIZE, [scroll = m_scroll](wxSizeEvent& e) {
            e.Skip();
            scroll->FitInside();
        });
    }

    PreferencesPage::~PreferencesPage() = default;

    SectionBox* PreferencesPage::AddSection(const wxString& title)
    {
        m_sections.push_back(std::make_unique<SectionBox>(m_scroll, title, kPrefLabelWidthDip, SectionBox::LabelAlign::Left));
        return m_sections.back().get();
    }

    void PreferencesPage::Place(SectionBox* section)
    {
        const int sides = m_hasPlacedSection ? (wxLEFT | wxRIGHT | wxBOTTOM) : wxALL;
        m_layout->Add(section->Sizer(), wxSizerFlags().Expand().Border(sides, Theme::Grid(3)));
        m_hasPlacedSection = true;
    }

    void PreferencesPage::Finish()
    {
        m_scroll->SetSizer(m_layout);
        m_scroll->FitInside();
    }

    void PreferencesPage::RefreshTheme()
    {
        m_scroll->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        for (const auto& sec : m_sections) {
            sec->RefreshTheme();
        }
    }

} // namespace rme::ui::dialogs
