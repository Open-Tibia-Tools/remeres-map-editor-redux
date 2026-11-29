// SPDX-License-Identifier: MIT
#include "ui/controls/path_picker_row.h"

#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/sizer.h>
#include <wx/tooltip.h>

#include "ui/controls/themed_button.h"
#include "ui/theme.h"
#include "util/image_manager.h"

namespace rme::ui::controls {

    wxDEFINE_EVENT(EVT_PATH_PICKER_CHANGED, wxCommandEvent);
    wxDEFINE_EVENT(EVT_PATH_PICKER_COMMITTED, wxCommandEvent);

    PathPickerRow::PathPickerRow(wxWindow* parent, bool isDirectory, const wxString& fileFilter) :
        wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE | wxTAB_TRAVERSAL),
        m_isDirectory(isDirectory),
        m_fileFilter(fileFilter)
    {
        if (parent) {
            SetBackgroundColour(parent->GetBackgroundColour());
        }

        auto* sizer = new wxBoxSizer(wxHORIZONTAL);

        m_textCtrl = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
        m_textCtrl->SetMinSize(FromDIP(wxSize(200, 28)));
        m_textCtrl->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_textCtrl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        sizer->Add(m_textCtrl, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, FromDIP(4)));

        m_browseBtn = new wxButton(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(30, 28)), wxBU_NOTEXT);
        m_browseBtn->SetMinSize(FromDIP(wxSize(30, 28)));
        m_browseBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(m_isDirectory ? ICON_FOLDER_OPEN : ICON_FILE, Theme::Get(Theme::Role::Text)));
        ApplyThemeButtonStyle(m_browseBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        m_browseBtn->SetToolTip(m_isDirectory ? "Browse folder..." : "Browse file...");
        m_browseBtn->SetCursor(wxCursor(wxCURSOR_HAND));
        sizer->Add(m_browseBtn, wxSizerFlags().CenterVertical());

        SetSizer(sizer);

        m_browseBtn->Bind(wxEVT_BUTTON, &PathPickerRow::OnBrowse, this);
        m_textCtrl->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
            if (!m_suppressEvents) {
                EmitChanged();
            }
        });
        m_textCtrl->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) {
            if (!m_suppressEvents) {
                EmitCommitted();
            }
        });
        m_textCtrl->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) {
            if (!m_suppressEvents) {
                EmitCommitted();
            }
            e.Skip();
        });
    }

    void PathPickerRow::DoSetToolTip(wxToolTip* tip)
    {
        wxPanel::DoSetToolTip(tip);
        if (m_textCtrl) {
            m_textCtrl->SetToolTip(tip ? tip->GetTip() : wxString());
        }
    }

    wxString PathPickerRow::GetPath() const
    {
        return m_textCtrl ? m_textCtrl->GetValue() : wxString();
    }

    void PathPickerRow::SetPath(const wxString& path)
    {
        if (!m_textCtrl) {
            return;
        }
        m_suppressEvents = true;
        m_textCtrl->ChangeValue(path);
        m_suppressEvents = false;
    }

    void PathPickerRow::Clear()
    {
        SetPath(wxEmptyString);
    }

    void PathPickerRow::SetHint(const wxString& placeholder)
    {
        if (m_textCtrl) {
            m_textCtrl->SetHint(placeholder);
        }
    }

    void PathPickerRow::SetEditableAndEnabled(bool enabled)
    {
        Enable(enabled);
        if (m_textCtrl) {
            m_textCtrl->Enable(enabled);
        }
        if (m_browseBtn) {
            m_browseBtn->Enable(enabled);
        }
    }

    void PathPickerRow::SetFallbackDirHint(std::function<wxString()> hintFn)
    {
        m_fallbackDirHint = std::move(hintFn);
    }

    void PathPickerRow::OnBrowse(wxCommandEvent& WXUNUSED(event))
    {
        wxString startDir;
        const wxString cur = GetPath().Trim(true).Trim(false);
        if (!cur.IsEmpty()) {
            if (wxFileName::DirExists(cur)) {
                startDir = cur;
            } else if (const wxFileName fn(cur); fn.FileExists()) {
                startDir = fn.GetPath();
            }
        }
        if (startDir.IsEmpty() && m_fallbackDirHint) {
            const wxString hint = m_fallbackDirHint().Trim(true).Trim(false);
            if (!hint.IsEmpty()) {
                if (wxFileName::DirExists(hint)) {
                    startDir = hint;
                } else if (const wxFileName fn(hint); fn.FileExists()) {
                    startDir = fn.GetPath();
                }
            }
        }

        wxString selected;
        if (m_isDirectory) {
            wxDirDialog dlg(this, "Select folder", startDir, wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
            if (dlg.ShowModal() == wxID_OK) {
                selected = dlg.GetPath();
            }
        } else {
            const wxString wildcard = m_fileFilter.IsEmpty() ? wxString("All files (*.*)|*.*") : m_fileFilter;
            wxFileDialog dlg(this, "Select file", startDir, wxEmptyString, wildcard, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
            if (dlg.ShowModal() == wxID_OK) {
                selected = dlg.GetPath();
            }
        }

        if (!selected.IsEmpty()) {
            SetPath(selected);
            EmitChanged();
            EmitCommitted();
        }
    }

    void PathPickerRow::EmitChanged()
    {
        wxCommandEvent evt(EVT_PATH_PICKER_CHANGED, GetId());
        evt.SetEventObject(this);
        evt.SetString(GetPath());
        ProcessWindowEvent(evt);
    }

    void PathPickerRow::EmitCommitted()
    {
        wxCommandEvent evt(EVT_PATH_PICKER_COMMITTED, GetId());
        evt.SetEventObject(this);
        evt.SetString(GetPath());
        ProcessWindowEvent(evt);
    }

    void PathPickerRow::RefreshTheme()
    {
        if (auto* parent = GetParent()) {
            SetBackgroundColour(parent->GetBackgroundColour());
        }
        if (m_textCtrl) {
            m_textCtrl->SetBackgroundColour(Theme::Get(Theme::Role::Background));
            m_textCtrl->SetForegroundColour(Theme::Get(Theme::Role::Text));
            m_textCtrl->Refresh();
        }
        if (m_browseBtn) {
            ApplyThemeButtonStyle(m_browseBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
            m_browseBtn->SetBitmap(
                IMAGE_MANAGER.GetBitmapBundle(m_isDirectory ? ICON_FOLDER_OPEN : ICON_FILE, Theme::Get(Theme::Role::Text))
            );
            m_browseBtn->Refresh();
        }
    }

} // namespace rme::ui::controls
