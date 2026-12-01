// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_dialog.h"

#include <wx/button.h>
#include <wx/notebook.h>
#include <wx/sizer.h>
#include <wx/vector.h>

#include "ui/controls/themed_button.h"
#include "ui/dialog_util.h"
#include "ui/dialogs/preferences/preferences_compatibility_tab.h"
#include "ui/dialogs/preferences/preferences_editor_tab.h"
#include "ui/dialogs/preferences/preferences_general_tab.h"
#include "ui/dialogs/preferences/preferences_graphics_tab.h"
#include "ui/dialogs/preferences/preferences_interface_tab.h"
#include "ui/theme.h"
#include "util/image_manager.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::PreferenceDraft;

    PreferencesDialog::PreferencesDialog(wxWindow* parent) :
        wxDialog(
            parent, wxID_ANY, "Preferences", wxDefaultPosition, parent ? parent->FromDIP(wxSize(860, 640)) : wxSize(860, 640),
            wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER
        ),
        m_applyService(this)
    {
        SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        SetForegroundColour(Theme::Get(Theme::Role::Text));
        SetMinSize(FromDIP(wxSize(820, 560)));

        wxIcon icon;
        icon.CopyFromBitmap(IMAGE_MANAGER.GetBitmap(ICON_GEAR, FromDIP(wxSize(32, 32))));
        SetIcon(icon);

        BuildUi();
        m_persistedBaseline = m_applyService.LoadDraft();
        PopulateTabs(m_persistedBaseline);
        CentreOnParent();
    }

    PreferencesDialog::~PreferencesDialog() = default;

    void PreferencesDialog::BuildUi()
    {
        auto* root = new wxBoxSizer(wxVERTICAL);

        m_tabs = new wxNotebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxNB_TOP);
        m_tabs->SetBackgroundColour(Theme::Get(Theme::Role::Surface));
        m_tabs->SetForegroundColour(Theme::Get(Theme::Role::Text));
        RebuildTabIcons();

        m_pages.push_back(std::make_unique<GeneralPreferencesTab>(m_tabs));
        m_tabs->AddPage(m_pages.back()->Page(), "General", true, 0);
        m_pages.push_back(std::make_unique<EditorPreferencesTab>(m_tabs));
        m_tabs->AddPage(m_pages.back()->Page(), "Editor", false, 1);
        m_pages.push_back(std::make_unique<GraphicsPreferencesTab>(m_tabs));
        m_tabs->AddPage(m_pages.back()->Page(), "Graphics", false, 2);
        m_pages.push_back(std::make_unique<InterfacePreferencesTab>(m_tabs));
        m_tabs->AddPage(m_pages.back()->Page(), "Interface", false, 3);
        m_pages.push_back(std::make_unique<CompatibilityPreferencesTab>(m_tabs));
        m_tabs->AddPage(m_pages.back()->Page(), "Compatibility", false, 4);

        root->Add(m_tabs, wxSizerFlags(1).Expand().Border(wxALL, Theme::Grid(3)));
        BuildFooter(root);
        SetSizer(root);

        m_defaultsBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRestoreDefaults(); });
        m_applyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SaveSettings(); });
        m_saveBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (SaveSettings()) {
                Dismiss(wxID_OK);
            }
        });
        m_cancelBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Dismiss(wxID_CANCEL); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Dismiss(wxID_CANCEL); });
    }

    void PreferencesDialog::BuildFooter(wxBoxSizer* root)
    {
        const wxColour textCol = Theme::Get(Theme::Role::Text);
        const wxColour onAccentCol = Theme::Get(Theme::Role::TextOnAccent);
        auto* footer = new wxBoxSizer(wxHORIZONTAL);

        m_defaultsBtn = new wxButton(this, wxID_ANY, "Restore Defaults");
        m_defaultsBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_defaultsBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_UNDO, textCol));
        m_defaultsBtn->SetToolTip("Reset all preferences across all tabs to their factory defaults");
        ApplyThemeButtonStyle(m_defaultsBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_defaultsBtn, wxSizerFlags().CenterVertical());

        footer->AddStretchSpacer();

        m_applyBtn = new wxButton(this, wxID_APPLY, "Apply");
        m_applyBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_applyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SYNC, textCol));
        m_applyBtn->SetToolTip("Apply and save changes immediately without closing");
        ApplyThemeButtonStyle(m_applyBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_applyBtn, wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));

        m_saveBtn = new wxButton(this, wxID_OK, "Save Preferences");
        m_saveBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_saveBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_CHECK, onAccentCol));
        m_saveBtn->SetToolTip("Save all changes to config.toml and close Preferences.");
        m_saveBtn->SetDefault();
        ApplyThemeButtonStyle(m_saveBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        footer->Add(m_saveBtn, wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));

        m_cancelBtn = new wxButton(this, wxID_CANCEL, "Cancel");
        m_cancelBtn->SetMinSize(wxSize(-1, FromDIP(30)));
        m_cancelBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK, textCol));
        m_cancelBtn->SetToolTip("Discard unapplied changes made since opening this dialog.");
        ApplyThemeButtonStyle(m_cancelBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        footer->Add(m_cancelBtn, wxSizerFlags().CenterVertical());

        root->Add(footer, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, Theme::Grid(3)));
    }

    void PreferencesDialog::PopulateTabs(const PreferenceDraft& draft)
    {
        for (const auto& page : m_pages) {
            page->Populate(draft);
        }
    }

    PreferenceDraft PreferencesDialog::ReadDraftFromTabs() const
    {
        PreferenceDraft draft;
        for (const auto& page : m_pages) {
            page->ReadInto(draft);
        }
        return draft;
    }

    bool PreferencesDialog::SaveSettings()
    {
        const auto saved = m_applyService.Apply(m_persistedBaseline, ReadDraftFromTabs(), [this] { RefreshTheme(); });
        if (!saved) {
            return false;
        }
        m_persistedBaseline = *saved;
        for (const auto& page : m_pages) {
            page->OnSaved(*saved);
        }
        return true;
    }

    void PreferencesDialog::OnRestoreDefaults()
    {
        const int res = DialogUtil::PopupDialog(
            this, "Restore Default Settings", "Are you sure you want to restore all editor preferences to their default values?",
            wxYES_NO | wxICON_QUESTION
        );
        if (res != wxID_YES) {
            return;
        }
        PopulateTabs(rme::app::preferences::MakeDefaultPreferenceDraft());
        SaveSettings();
    }

    void PreferencesDialog::Dismiss(int returnCode)
    {
        if (IsModal()) {
            EndModal(returnCode);
        } else {
            Destroy();
        }
    }

    void PreferencesDialog::RebuildTabIcons()
    {
        const wxColour tint = Theme::Get(Theme::Role::Text);
        wxVector<wxBitmapBundle> images;
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_GEAR, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_SLIDERS, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_PALETTE, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_COMPUTER_MOUSE, tint));
        images.push_back(IMAGE_MANAGER.GetBitmapBundle(ICON_SERVER, tint));
        m_tabs->SetImages(images);
    }

    void PreferencesDialog::RefreshTheme()
    {
        Freeze();
        const wxColour surf = Theme::Get(Theme::Role::Surface);
        const wxColour text = Theme::Get(Theme::Role::Text);
        const wxColour onAccent = Theme::Get(Theme::Role::TextOnAccent);
        SetBackgroundColour(surf);
        SetForegroundColour(text);

        m_tabs->SetBackgroundColour(surf);
        m_tabs->SetForegroundColour(text);
        RebuildTabIcons();
        for (const auto& page : m_pages) {
            page->RefreshTheme();
        }

        m_defaultsBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_UNDO, text));
        ApplyThemeButtonStyle(m_defaultsBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        m_cancelBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK, text));
        ApplyThemeButtonStyle(m_cancelBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        m_applyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_SYNC, text));
        ApplyThemeButtonStyle(m_applyBtn, Theme::Role::SecondaryButton, Theme::Role::Text);
        m_saveBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_CHECK, onAccent));
        ApplyThemeButtonStyle(m_saveBtn, Theme::Role::PrimaryButton, Theme::Role::TextOnAccent);
        Thaw();
        Refresh();
    }

} // namespace rme::ui::dialogs
