// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_compatibility_tab.h"

#include <algorithm>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/stattext.h>

#include "app/preferences/preferences_model.h"
#include "ui/controls/section_box.h"
#include "ui/theme.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::PreferenceDraft;

    CompatibilityPreferencesTab::CompatibilityPreferencesTab(wxWindow* parent) :
        m_page(parent)
    {
        auto* wpSec = m_page.AddSection("Waypoints");
        m_waypointStorageChoice = MakeChoice(wpSec->Host());
        m_waypointStorageChoice->Append("In OTBM (Recommended / Standard)");
        m_waypointStorageChoice->Append("External XML (<map>-waypoint.xml)");
        m_waypointStorageChoice->Append("Both (OTBM and XML)");
        wpSec->AddFormRow(
            "Waypoint Storage:", m_waypointStorageChoice, true,
            "Choose whether waypoints are saved inside the .otbm binary file, in a sidecar <map>-waypoint.xml file, or both."
        );

        m_compatNoticeLbl = new wxStaticText(
            wpSec->Host(), wxID_ANY,
            "When opening a map, waypoints in OTBM and/or external XML load and merge automatically. On save, waypoints migrate to your "
            "chosen format."
        );
        m_compatNoticeLbl->SetFont(Theme::GetFont(8, false));
        m_compatNoticeLbl->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_compatNoticeLbl->SetBackgroundColour(wpSec->Host()->GetBackgroundColour());
        m_compatNoticeLbl->Wrap(m_page.Window()->FromDIP(600));
        wpSec->AddFullRow(m_compatNoticeLbl, 2);
        m_page.Place(wpSec);

        auto* otbmSec = m_page.AddSection("OTBM Serialization");
        m_saveOtbMagicChk = AddCheckBoxRow(
            otbmSec, "Write explicit \"OTBM\" header magic bytes on save",
            "Writes 'OTBM' instead of zero bytes in the 4-byte file identifier when saving OTBM files."
        );
        m_page.Place(otbmSec);

        m_page.Finish();
    }

    wxWindow* CompatibilityPreferencesTab::Page() const noexcept
    {
        return m_page.Window();
    }

    void CompatibilityPreferencesTab::Populate(const PreferenceDraft& draft)
    {
        m_waypointStorageChoice->SetSelection(std::clamp(draft.waypointStorageFormat, 0, 2));
        m_saveOtbMagicChk->SetValue(draft.saveWithOtbMagicNumber);
    }

    void CompatibilityPreferencesTab::ReadInto(PreferenceDraft& draft) const
    {
        draft.waypointStorageFormat = std::clamp(m_waypointStorageChoice->GetSelection(), 0, 2);
        draft.saveWithOtbMagicNumber = m_saveOtbMagicChk->GetValue();
    }

    void CompatibilityPreferencesTab::RefreshTheme()
    {
        m_page.RefreshTheme();
        m_compatNoticeLbl->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
        m_compatNoticeLbl->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
    }

} // namespace rme::ui::dialogs
