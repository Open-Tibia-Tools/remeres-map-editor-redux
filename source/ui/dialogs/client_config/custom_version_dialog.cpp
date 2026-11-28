// SPDX-License-Identifier: MIT
#include "ui/dialogs/client_config/custom_version_dialog.h"

#include <charconv>

#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/valnum.h>

#include "ui/controls/themed_button.h"
#include "ui/theme.h"
#include "util/common.h"

namespace rme::ui::dialogs {

    CustomVersionDialog::CustomVersionDialog(wxWindow* parent) :
        wxDialog(parent, wxID_ANY, "Custom Version", wxDefaultPosition, wxDefaultSize, wxCAPTION | wxCLOSE_BOX)
    {
        SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        SetForegroundColour(Theme::Get(Theme::Role::Text));

        auto* root = new wxBoxSizer(wxVERTICAL);
        auto* form = new wxFlexGridSizer(2, FromDIP(8), FromDIP(10));
        form->AddGrowableCol(1, 1);

        auto* nameLbl = new wxStaticText(this, wxID_ANY, "Name:");
        nameLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_nameEdit = new wxTextCtrl(this, wxID_ANY);
        m_nameEdit->SetHint("e.g. Custom 10.98");
        m_nameEdit->SetMinSize(wxSize(FromDIP(200), -1));
        m_nameEdit->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_nameEdit->SetForegroundColour(Theme::Get(Theme::Role::Text));
        form->Add(nameLbl, wxSizerFlags().Align(wxALIGN_RIGHT | wxALIGN_CENTER_VERTICAL));
        form->Add(m_nameEdit, wxSizerFlags(1).Expand());

        auto* verLbl = new wxStaticText(this, wxID_ANY, "Version:");
        verLbl->SetForegroundColour(Theme::Get(Theme::Role::Text));
        wxIntegerValidator<uint32_t> verValidator;
        verValidator.SetRange(1, 99999);
        m_versionEdit = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, verValidator);
        m_versionEdit->SetHint("e.g. 1099");
        m_versionEdit->SetBackgroundColour(Theme::Get(Theme::Role::Background));
        m_versionEdit->SetForegroundColour(Theme::Get(Theme::Role::Text));
        form->Add(verLbl, wxSizerFlags().Align(wxALIGN_RIGHT | wxALIGN_CENTER_VERTICAL));
        form->Add(m_versionEdit, wxSizerFlags(1).Expand());

        root->Add(form, wxSizerFlags().Expand().Border(wxALL, FromDIP(16)));

        auto* btns = new wxBoxSizer(wxHORIZONTAL);
        btns->AddStretchSpacer();
        m_okBtn = new wxButton(this, wxID_OK, "OK");
        m_okBtn->SetDefault();
        m_okBtn->Enable(false);
        ApplyThemeButtonStyle(m_okBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        btns->Add(m_okBtn, wxSizerFlags().Border(wxRIGHT, FromDIP(8)));

        auto* cancelBtn = new wxButton(this, wxID_CANCEL, "Cancel");
        ApplyThemeButtonStyle(cancelBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        btns->Add(cancelBtn, 0);
        btns->AddStretchSpacer();

        root->Add(btns, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(16)));
        SetSizerAndFit(root);
        CentreOnParent();

        m_nameEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { UpdateOkState(); });
        m_versionEdit->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { UpdateOkState(); });
    }

    void CustomVersionDialog::UpdateOkState()
    {
        const wxString name = m_nameEdit->GetValue().Trim(true).Trim(false);
        const uint32_t ver = GetVersionNumber();
        m_okBtn->Enable(!name.IsEmpty() && ver > 0);
    }

    wxString CustomVersionDialog::GetVersionName() const
    {
        return m_nameEdit ? m_nameEdit->GetValue().Trim(true).Trim(false) : wxString();
    }

    uint32_t CustomVersionDialog::GetVersionNumber() const
    {
        if (!m_versionEdit) {
            return 0;
        }
        const std::string s = nstr(m_versionEdit->GetValue().Trim(true).Trim(false));
        uint32_t v = 0;
        const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
        return (ec == std::errc() && ptr == s.data() + s.size()) ? v : 0;
    }

} // namespace rme::ui::dialogs
