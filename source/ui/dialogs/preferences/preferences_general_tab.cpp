// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_general_tab.h"

#include <algorithm>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

#include "app/preferences/preferences_model.h"
#include "map/position_format.h"
#include "ui/controls/section_box.h"
#include "ui/theme.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::PreferenceDraft;

    GeneralPreferencesTab::GeneralPreferencesTab(wxWindow* parent) :
        m_page(parent)
    {
        auto* startupSec = m_page.AddSection("Startup");
        m_welcomeDialogChk = AddCheckBoxRow(
            startupSec, "Show welcome dialog on startup",
            "Opens the Welcome screen with recent maps and quick actions when the editor launches."
        );
        m_useUpdaterChk = AddCheckBoxRow(
            startupSec, "Check for updates on startup",
            "Periodically checks online for newer Remere's Map Editor Redux releases when starting up."
        );
        m_onlyOneInstanceChk = AddCheckBoxRow(
            startupSec, "Open maps in the same instance",
            "Reuses the active editor window when opening .otbm files from Explorer instead of launching a second instance."
        );
        m_page.Place(startupSec);

        auto* safetySec = m_page.AddSection("Map Safety & Verification");
        m_alwaysMakeBackupChk = AddCheckBoxRow(
            safetySec, "Always create timestamped map backups on save",
            "Saves a timestamped backup copy of the existing map file before overwriting it."
        );
        m_showLoadWarningsChk = AddCheckBoxRow(
            safetySec, "Show load warnings in a dialog (otherwise write load-warnings.log)",
            "Displays non-fatal warnings after loading a map instead of only logging them to load-warnings.log."
        );
        m_showMissingItemsWarnChk = AddCheckBoxRow(
            safetySec, "Show missing items warning on map load",
            "Opens a summary dialog when the loaded map references item IDs missing from your active client/server data."
        );
        m_page.Place(safetySec);

        auto* perfSec = m_page.AddSection("Action History & Performance");
        m_undoSizeSpin = MakeSpin(perfSec->Host(), 10, 50000);
        m_undoMemSizeSpin = MakeSpin(perfSec->Host(), 5, 65536);
        m_minimapDelaySpin = MakeSpin(perfSec->Host(), 50, 5000);
        perfSec->AddFormRow(
            "Undo Queue Size:", m_undoSizeSpin, false, "Maximum number of map edit actions kept in the Undo/Redo history stack."
        );
        perfSec->AddFormRow(
            "Undo Memory Limit (MB):", m_undoMemSizeSpin, false,
            "Memory budget (in megabytes) for Undo history before the oldest steps are trimmed."
        );
        perfSec->AddFormRow(
            "Minimap Update Delay (ms):", m_minimapDelaySpin, false,
            "Minimum delay in milliseconds before refreshing the minimap preview after map edits."
        );
        m_page.Place(perfSec);

        auto* clipSec = m_page.AddSection("Clipboard Coordinates");
        m_copyPosFormatChoice = MakeChoice(clipSec->Host());
        for (const PositionFormatInfo& info : kPositionFormats) {
            m_copyPosFormatChoice->Append(wxString::FromUTF8(info.label));
        }
        clipSec->AddFormRow(
            "Position Format:", m_copyPosFormatChoice, true,
            "Coordinate syntax used when copying tile positions to the clipboard (Copy Position)."
        );

        m_copyPosPreviewLbl = new wxStaticText(clipSec->Host(), wxID_ANY, "");
        m_copyPosPreviewLbl->SetFont(Theme::GetMonospaceFont(9, true));
        m_copyPosPreviewLbl->SetForegroundColour(Theme::Get(Theme::Role::Accent));
        m_copyPosPreviewLbl->SetBackgroundColour(clipSec->Host()->GetBackgroundColour());
        clipSec->AddFormRow(
            "Output Preview:", m_copyPosPreviewLbl, true, "Live preview of how coordinates will look when copied to the clipboard."
        );
        m_page.Place(clipSec);

        m_copyPosFormatChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { UpdatePositionPreview(); });

        m_page.Finish();
    }

    wxWindow* GeneralPreferencesTab::Page() const noexcept
    {
        return m_page.Window();
    }

    void GeneralPreferencesTab::Populate(const PreferenceDraft& draft)
    {
        m_welcomeDialogChk->SetValue(draft.welcomeDialog);
        m_useUpdaterChk->SetValue(draft.useUpdater);
        m_onlyOneInstanceChk->SetValue(draft.onlyOneInstance);
        m_alwaysMakeBackupChk->SetValue(draft.alwaysMakeBackup);
        m_showLoadWarningsChk->SetValue(draft.showLoadWarningsDialog);
        m_showMissingItemsWarnChk->SetValue(draft.showMissingItemsWarning);
        m_undoSizeSpin->SetValue(draft.undoSize);
        m_undoMemSizeSpin->SetValue(draft.undoMemSize);
        m_minimapDelaySpin->SetValue(draft.minimapUpdateDelay);
        m_copyPosFormatChoice->SetSelection(std::clamp(draft.copyPositionFormat, 0, static_cast<int>(m_copyPosFormatChoice->GetCount()) - 1)
        );
        UpdatePositionPreview();
    }

    void GeneralPreferencesTab::ReadInto(PreferenceDraft& draft) const
    {
        draft.welcomeDialog = m_welcomeDialogChk->GetValue();
        draft.useUpdater = m_useUpdaterChk->GetValue();
        draft.onlyOneInstance = m_onlyOneInstanceChk->GetValue();
        draft.alwaysMakeBackup = m_alwaysMakeBackupChk->GetValue();
        draft.showLoadWarningsDialog = m_showLoadWarningsChk->GetValue();
        draft.showMissingItemsWarning = m_showMissingItemsWarnChk->GetValue();
        draft.undoSize = m_undoSizeSpin->GetValue();
        draft.undoMemSize = m_undoMemSizeSpin->GetValue();
        draft.minimapUpdateDelay = m_minimapDelaySpin->GetValue();
        draft.copyPositionFormat = std::max(0, m_copyPosFormatChoice->GetSelection());
    }

    void GeneralPreferencesTab::RefreshTheme()
    {
        m_page.RefreshTheme();
        m_copyPosPreviewLbl->SetForegroundColour(Theme::Get(Theme::Role::Accent));
        m_copyPosPreviewLbl->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
    }

    void GeneralPreferencesTab::UpdatePositionPreview()
    {
        const auto fmt = PositionFormatFromSetting(m_copyPosFormatChoice->GetSelection());
        m_copyPosPreviewLbl->SetLabelText(wxString::FromUTF8(FormatPosition(Position(512, 1024, 7), fmt)));
        m_copyPosPreviewLbl->GetParent()->Layout();
    }

} // namespace rme::ui::dialogs
