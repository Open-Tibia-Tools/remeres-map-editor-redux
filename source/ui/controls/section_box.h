// SPDX-License-Identifier: MIT
#pragma once

#include <vector>

#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/weakref.h>

namespace rme::ui::controls {

    /// Standard native wxStaticBoxSizer section with 2-column aligned form rows and full-width rows.
    class SectionBox {
    public:
        enum class LabelAlign {
            Right,
            Left,
        };

        SectionBox(wxWindow* parent, const wxString& title, int labelWidthDip = 140, LabelAlign labelAlign = LabelAlign::Right);
        ~SectionBox() = default;

        SectionBox(const SectionBox&) = delete;
        SectionBox& operator=(const SectionBox&) = delete;

        void AddFormRow(const wxString& label, wxWindow* control, bool expandControl = true, const wxString& tooltip = wxEmptyString);
        void AddFormSizerRow(const wxString& label, wxSizer* sizer, bool expandSizer = true, const wxString& tooltip = wxEmptyString);
        void AddFullRow(wxWindow* control, int bottomBorderDip = 3);
        void AddFullSizerRow(wxSizer* sizer, int bottomBorderDip = 3);

        void SetRowVisible(wxWindow* control, bool visible);
        void Show(bool visible);
        void RefreshTheme();

        [[nodiscard]] wxStaticBox* Host() const noexcept
        {
            return m_box.get();
        }
        [[nodiscard]] wxStaticBoxSizer* Sizer() const noexcept
        {
            return m_boxSizer;
        }

    private:
        void EnsureFormGrid();
        wxStaticText* CreateFormLabel(const wxString& label);

        struct FormRowEntry {
            wxWindow* control = nullptr;
            wxSizerItem* labelItem = nullptr;
            wxSizerItem* controlItem = nullptr;
            wxFlexGridSizer* grid = nullptr;
        };

        int m_labelWidthPx = 0;
        LabelAlign m_labelAlign = LabelAlign::Right;
        wxWeakRef<wxStaticBox> m_box;
        wxStaticBoxSizer* m_boxSizer = nullptr;
        wxBoxSizer* m_contentSizer = nullptr;
        wxFlexGridSizer* m_currentFormGrid = nullptr;
        std::vector<wxWeakRef<wxStaticText>> m_rowLabels;
        std::vector<FormRowEntry> m_formRows;
    };

} // namespace rme::ui::controls
