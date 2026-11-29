// SPDX-License-Identifier: MIT
#include "ui/controls/section_box.h"

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/slider.h>
#include <wx/spinctrl.h>
#include <wx/textctrl.h>

#include "ui/theme.h"

namespace rme::ui::controls {

    namespace {

        void ApplyTooltipIfUnset(wxSizer* sizer, const wxString& tooltip)
        {
            if (!sizer || tooltip.IsEmpty()) {
                return;
            }
            for (wxSizerItem* item : sizer->GetChildren()) {
                if (!item) {
                    continue;
                }
                if (wxWindow* w = item->GetWindow()) {
                    if (w->GetToolTipText().IsEmpty()) {
                        w->SetToolTip(tooltip);
                    }
                } else if (wxSizer* childSizer = item->GetSizer()) {
                    ApplyTooltipIfUnset(childSizer, tooltip);
                }
            }
        }

    } // namespace

    SectionBox::SectionBox(wxWindow* parent, const wxString& title, int labelWidthDip, LabelAlign labelAlign) :
        m_labelWidthPx(labelWidthDip > 0 && parent ? parent->FromDIP(labelWidthDip) : 0), m_labelAlign(labelAlign)
    {
        m_boxSizer = new wxStaticBoxSizer(wxVERTICAL, parent, wxEmptyString);
        wxStaticBox* box = m_boxSizer->GetStaticBox();
        m_box = box;

        const wxColour bg = parent ? parent->GetBackgroundColour() : Theme::Get(Theme::Role::Surface);
        box->SetLabelText(title);
        box->SetFont(Theme::GetFont(9, true));
        box->SetForegroundColour(Theme::Get(Theme::Role::Text));
        box->SetBackgroundColour(bg);

        m_contentSizer = new wxBoxSizer(wxVERTICAL);
        m_boxSizer->Add(m_contentSizer, wxSizerFlags(1).Expand().Border(wxALL, box->FromDIP(8)));
    }

    void SectionBox::EnsureFormGrid()
    {
        if (m_currentFormGrid || !m_box || !m_contentSizer) {
            return;
        }
        wxStaticBox* box = m_box.get();
        m_currentFormGrid = new wxFlexGridSizer(2, box->FromDIP(7), box->FromDIP(10));
        m_currentFormGrid->AddGrowableCol(1, 1);
        const int topGap = m_contentSizer->IsEmpty() ? 0 : box->FromDIP(6);
        m_contentSizer->Add(m_currentFormGrid, wxSizerFlags().Expand().Border(wxTOP, topGap));
    }

    wxStaticText* SectionBox::CreateFormLabel(const wxString& label)
    {
        wxStaticBox* box = m_box.get();
        const int alignFlag = (m_labelAlign == LabelAlign::Left) ? wxALIGN_LEFT : wxALIGN_RIGHT;
        const long lblStyle = m_labelWidthPx > 0 ? (alignFlag | wxST_NO_AUTORESIZE) : alignFlag;
        auto* lbl = new wxStaticText(box, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, lblStyle);
        lbl->SetLabelText(label);
        lbl->SetFont(Theme::GetFont(9, false));
        lbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        lbl->SetBackgroundColour(box->GetBackgroundColour());
        if (m_labelWidthPx > 0) {
            lbl->SetMinSize(wxSize(m_labelWidthPx, -1));
        }
        m_rowLabels.emplace_back(lbl);
        return lbl;
    }

    void SectionBox::AddFormRow(const wxString& label, wxWindow* control, bool expandControl, const wxString& tooltip)
    {
        if (!control || !m_box) {
            return;
        }
        EnsureFormGrid();
        wxSizerItem* labelItem = nullptr;
        if (label.IsEmpty()) {
            labelItem = m_currentFormGrid->Add(m_labelWidthPx > 0 ? m_labelWidthPx : m_box->FromDIP(1), m_box->FromDIP(1));
        } else {
            wxStaticText* lbl = CreateFormLabel(label);
            if (!tooltip.IsEmpty()) {
                lbl->SetToolTip(tooltip);
            }
            const int sizerAlign = (m_labelAlign == LabelAlign::Left) ? wxALIGN_LEFT : wxALIGN_RIGHT;
            labelItem = m_currentFormGrid->Add(lbl, wxSizerFlags().Align(sizerAlign | wxALIGN_CENTER_VERTICAL));
        }
        if (!tooltip.IsEmpty() && control->GetToolTipText().IsEmpty()) {
            control->SetToolTip(tooltip);
        }

        wxSizerItem* controlItem = nullptr;
        if (expandControl) {
            controlItem = m_currentFormGrid->Add(control, wxSizerFlags(1).Expand().Align(wxALIGN_CENTER_VERTICAL));
        } else {
            controlItem = m_currentFormGrid->Add(control, wxSizerFlags().Align(wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL));
        }

        m_formRows.push_back(FormRowEntry {
            .control = control,
            .labelItem = labelItem,
            .controlItem = controlItem,
            .grid = m_currentFormGrid,
        });
    }

    void SectionBox::AddFormSizerRow(const wxString& label, wxSizer* sizer, bool expandSizer, const wxString& tooltip)
    {
        if (!sizer || !m_box) {
            return;
        }
        EnsureFormGrid();
        if (label.IsEmpty()) {
            m_currentFormGrid->Add(m_labelWidthPx > 0 ? m_labelWidthPx : m_box->FromDIP(1), m_box->FromDIP(1));
        } else {
            wxStaticText* lbl = CreateFormLabel(label);
            if (!tooltip.IsEmpty()) {
                lbl->SetToolTip(tooltip);
        }
            const int sizerAlign = (m_labelAlign == LabelAlign::Left) ? wxALIGN_LEFT : wxALIGN_RIGHT;
            m_currentFormGrid->Add(lbl, wxSizerFlags().Align(sizerAlign | wxALIGN_CENTER_VERTICAL));
        }
        ApplyTooltipIfUnset(sizer, tooltip);

        if (expandSizer) {
            m_currentFormGrid->Add(sizer, wxSizerFlags(1).Expand().Align(wxALIGN_CENTER_VERTICAL));
        } else {
            m_currentFormGrid->Add(sizer, wxSizerFlags().Align(wxALIGN_LEFT | wxALIGN_CENTER_VERTICAL));
        }
    }

    void SectionBox::AddFullRow(wxWindow* control, int bottomBorderDip)
    {
        if (!control || !m_box || !m_contentSizer) {
            return;
        }
        m_currentFormGrid = nullptr;
        const int topGap = m_contentSizer->IsEmpty() ? 0 : m_box->FromDIP(3);
        if (topGap > 0) {
            m_contentSizer->AddSpacer(topGap);
        }
        m_contentSizer->Add(control, wxSizerFlags().Expand().Border(wxBOTTOM, m_box->FromDIP(bottomBorderDip)));
    }

    void SectionBox::AddFullSizerRow(wxSizer* sizer, int bottomBorderDip)
    {
        if (!sizer || !m_box || !m_contentSizer) {
            return;
        }
        m_currentFormGrid = nullptr;
        const int topGap = m_contentSizer->IsEmpty() ? 0 : m_box->FromDIP(3);
        if (topGap > 0) {
            m_contentSizer->AddSpacer(topGap);
        }
        m_contentSizer->Add(sizer, wxSizerFlags().Expand().Border(wxBOTTOM, m_box->FromDIP(bottomBorderDip)));
    }

    void SectionBox::SetRowVisible(wxWindow* control, bool visible)
    {
        if (!control) {
            return;
        }
        for (const auto& entry : m_formRows) {
            if (entry.control != control) {
                continue;
            }
            if (entry.labelItem) {
                entry.labelItem->Show(visible);
            }
            if (entry.controlItem) {
                entry.controlItem->Show(visible);
            }
            control->Show(visible);
            if (entry.grid) {
                entry.grid->Layout();
            }
        }
        if (m_contentSizer) {
            m_contentSizer->Layout();
        }
        if (m_boxSizer) {
            m_boxSizer->Layout();
        }
    }

    void SectionBox::Show(bool visible)
    {
        if (m_boxSizer) {
            m_boxSizer->ShowItems(visible);
        }
        if (m_box) {
            m_box->Show(visible);
        }
    }

    void SectionBox::RefreshTheme()
    {
        wxStaticBox* box = m_box.get();
        if (!box) {
            return;
        }
        const wxColour surfBg = box->GetParent() ? box->GetParent()->GetBackgroundColour() : Theme::Get(Theme::Role::Surface);
        const wxColour inputBg = Theme::Get(Theme::Role::Background);
        const wxColour textCol = Theme::Get(Theme::Role::Text);

        box->SetBackgroundColour(surfBg);
        box->SetForegroundColour(textCol);

        for (wxWindow* child : box->GetChildren()) {
            if (!child) {
                continue;
            }
            if (dynamic_cast<wxTextCtrl*>(child) || dynamic_cast<wxSpinCtrl*>(child) || dynamic_cast<wxChoice*>(child)) {
                child->SetBackgroundColour(inputBg);
                child->SetForegroundColour(textCol);
            } else if (dynamic_cast<wxCheckBox*>(child) || dynamic_cast<wxStaticText*>(child) || dynamic_cast<wxSlider*>(child)) {
                child->SetBackgroundColour(surfBg);
                child->SetForegroundColour(textCol);
            }
            child->Refresh();
        }
        for (const auto& lblRef : m_rowLabels) {
            if (wxStaticText* lbl = lblRef.get()) {
                lbl->SetForegroundColour(textCol);
                lbl->SetBackgroundColour(surfBg);
            }
        }
        box->Refresh();
    }

} // namespace rme::ui::controls
