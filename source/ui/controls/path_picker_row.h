// SPDX-License-Identifier: MIT
#pragma once

#include <functional>

#include <wx/button.h>
#include <wx/panel.h>
#include <wx/textctrl.h>

namespace rme::ui::controls {

    wxDECLARE_EVENT(EVT_PATH_PICKER_CHANGED, wxCommandEvent);
    wxDECLARE_EVENT(EVT_PATH_PICKER_COMMITTED, wxCommandEvent);

    /// Composite path input pairing an expanding wxTextCtrl with a themed browse button.
    class PathPickerRow : public wxPanel {
    public:
        PathPickerRow(wxWindow* parent, bool isDirectory, const wxString& fileFilter = wxEmptyString);

        [[nodiscard]] wxString GetPath() const;
        void SetPath(const wxString& path);
        void Clear();
        void SetHint(const wxString& placeholder);
        void SetEditableAndEnabled(bool enabled);

        void SetFallbackDirHint(std::function<wxString()> hintFn);

        [[nodiscard]] wxTextCtrl* TextCtrl() const noexcept
        {
            return m_textCtrl;
        }
        [[nodiscard]] wxButton* BrowseButton() const noexcept
        {
            return m_browseBtn;
        }

        void RefreshTheme();

    protected:
        void DoSetToolTip(wxToolTip* tip) override;

    private:
        void OnBrowse(wxCommandEvent& event);
        void EmitChanged();
        void EmitCommitted();

        bool m_isDirectory = false;
        bool m_suppressEvents = false;
        wxString m_fileFilter;
        std::function<wxString()> m_fallbackDirHint;

        wxTextCtrl* m_textCtrl = nullptr;
        wxButton* m_browseBtn = nullptr;
    };

} // namespace rme::ui::controls
