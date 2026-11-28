// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <optional>

#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/textctrl.h>

namespace rme::ui::dialogs {

    /// Modal dialog for entering a custom client name and numeric version.
    class CustomVersionDialog : public wxDialog {
    public:
        explicit CustomVersionDialog(wxWindow* parent);

        [[nodiscard]] wxString GetVersionName() const;
        [[nodiscard]] std::optional<uint32_t> GetVersionNumber() const;

    private:
        void UpdateOkState();

        wxTextCtrl* m_nameEdit = nullptr;
        wxTextCtrl* m_versionEdit = nullptr;
        wxButton* m_okBtn = nullptr;
    };

} // namespace rme::ui::dialogs
