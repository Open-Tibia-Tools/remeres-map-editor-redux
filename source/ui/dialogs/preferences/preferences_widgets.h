// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <vector>

#include <wx/string.h>

class wxBoxSizer;
class wxCheckBox;
class wxChoice;
class wxScrolledWindow;
class wxSpinCtrl;
class wxWindow;

namespace rme::ui::controls {
    class SectionBox;
} // namespace rme::ui::controls

namespace rme::ui::dialogs {

    inline constexpr int kPrefLabelWidthDip = 175;

    [[nodiscard]] wxCheckBox*
    AddCheckBoxRow(rme::ui::controls::SectionBox* sec, const wxString& label, const wxString& tip = wxEmptyString);
    [[nodiscard]] wxChoice* MakeChoice(wxWindow* parent);
    [[nodiscard]] wxSpinCtrl* MakeSpin(wxWindow* host, int minV, int maxV, int widthDip = 140);

    /// Scrollable notebook page that owns its SectionBoxes and stacks them vertically.
    class PreferencesPage {
    public:
        explicit PreferencesPage(wxWindow* parent);
        ~PreferencesPage();

        PreferencesPage(const PreferencesPage&) = delete;
        PreferencesPage& operator=(const PreferencesPage&) = delete;

        [[nodiscard]] rme::ui::controls::SectionBox* AddSection(const wxString& title);
        /// Appends a filled section to the page layout (first section gets a full border).
        void Place(rme::ui::controls::SectionBox* section);
        void Finish();
        void RefreshTheme();

        [[nodiscard]] wxScrolledWindow* Window() const noexcept
        {
            return m_scroll;
        }

    private:
        wxScrolledWindow* m_scroll = nullptr;
        wxBoxSizer* m_layout = nullptr;
        std::vector<std::unique_ptr<rme::ui::controls::SectionBox>> m_sections;
        bool m_hasPlacedSection = false;
    };

} // namespace rme::ui::dialogs
