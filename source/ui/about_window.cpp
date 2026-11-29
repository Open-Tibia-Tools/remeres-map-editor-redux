//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#include "app/main.h"

#include "ui/gui.h"
#include "ui/dialog_util.h"

#include "ui/about_window.h"
#include "util/image_manager.h"
#include <filesystem>
#include <fstream>
#include <typeinfo>
#include <memory>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>

//=============================================================================
// About Window - Information window about the application

AboutWindow::AboutWindow(wxWindow* parent) :
	wxDialog(parent, wxID_ANY, "About", wxDefaultPosition, wxDefaultSize, wxRESIZE_BORDER | wxCAPTION | wxCLOSE_BOX) {
	wxString about;

    about << __W_RME_APPLICATION_NAME__ << "\n";
	about << "(based on Remere's Map Editor)\n\n";
	about << "This program is a map editor for game servers\nthat derivied from OpenTibia project.\n\n";
	about << "Brought to you by OTAcademy\n\n";

	about << "Version " << __W_RME_VERSION__ << " for ";
	about <<
#ifdef __WINDOWS__
		"Windows";
#elif __LINUX__
		"Linux";
#elif __APPLE__
		"macOS";
#else
		"other OS";
#endif
	about << "\n\n";

	about << "Using " << wxVERSION_STRING << " interface\n";
	const char* gl_version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
	about << "OpenGL version " << (gl_version ? wxstr(reinterpret_cast<const char*>(gl_version)) : wxString("Unknown")) << "\n";
	about << "\n";
	about << "This program comes with ABSOLUTELY NO WARRANTY;\n";
	about << "for details see the LICENSE file.\n";
	about << "This is free software, and you are welcome to redistribute it\n";
	about << "under certain conditions.\n";
	about << "\n";
	about << "Compiled on: " << __TDATE__ << " : " << __TTIME__ << "\n";
	about << "Compiled with: " << BOOST_COMPILER << "\n";

	topsizer = new wxBoxSizer(wxVERTICAL);

	topsizer->Add(new wxStaticText(this, wxID_ANY, about), wxSizerFlags(1).Border(wxALL, 20));

	wxSizer* choicesizer = new wxBoxSizer(wxHORIZONTAL);
	wxButton* okBtn = new wxButton(this, wxID_OK, "OK");
	okBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_CHECK));
	okBtn->SetToolTip("Close this window");
	choicesizer->Add(okBtn, wxSizerFlags(1).Center());

	wxButton* copyBtn = new wxButton(this, wxID_COPY, "Copy Version Info");
	copyBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_COPY));
	copyBtn->Bind(wxEVT_BUTTON, [about, copyBtn](wxCommandEvent&) {
		if (wxTheClipboard->Open()) {
			wxTheClipboard->SetData(new wxTextDataObject(about));
			wxTheClipboard->Close();
			DialogUtil::ShowRichToolTip("Copied!", "Version details copied to clipboard.", copyBtn);
		}
	});
	copyBtn->SetToolTip("Copy version information to clipboard");
	choicesizer->Add(copyBtn, wxSizerFlags(1).Center().Border(wxLEFT, 10));

	wxButton* websiteBtn = new wxButton(this, wxID_ANY, "Visit Website");
	websiteBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_GLOBE));
	websiteBtn->Bind(wxEVT_BUTTON, [](wxCommandEvent&) {
		::wxLaunchDefaultBrowser(__SITE_URL__, wxBROWSER_NEW_WINDOW);
	});
	websiteBtn->SetToolTip("Open the official website in your browser");
	choicesizer->Add(websiteBtn, wxSizerFlags(1).Center().Border(wxLEFT, 10));

	topsizer->Add(choicesizer, wxSizerFlags().Center().Border(wxLEFT | wxRIGHT | wxBOTTOM, 20));

	wxAcceleratorEntry entries[1];
	entries[0].Set(wxACCEL_NORMAL, WXK_ESCAPE, wxID_CANCEL);
	wxAcceleratorTable accel(1, entries);
	SetAcceleratorTable(accel);

	SetSizerAndFit(topsizer);
	Centre(wxBOTH);

	Bind(wxEVT_BUTTON, &AboutWindow::OnClickOK, this, wxID_OK);
	Bind(wxEVT_BUTTON, &AboutWindow::OnClickLicense, this, ABOUT_VIEW_LICENSE);
	Bind(wxEVT_MENU, &AboutWindow::OnClickOK, this, wxID_CANCEL);

	SetIcons(IMAGE_MANAGER.GetIconBundle(ICON_INFO));
}

AboutWindow::~AboutWindow() {
	////
}

void AboutWindow::OnClickOK(wxCommandEvent& WXUNUSED(event)) {
	EndModal(0);
}

void AboutWindow::OnClickLicense(wxCommandEvent& WXUNUSED(event)) {
	FileName path;
	try {
		path = wxStandardPaths::Get().GetExecutablePath();
	} catch (std::bad_cast&) {
		return;
	}
	path.SetFullName("COPYING.txt");
	// std::filesystem::path keeps non-ASCII install paths intact on every platform;
	// std::ifstream only takes a std::wstring as an MSVC extension.
	std::ifstream gpl(std::filesystem::path(path.GetFullPath().ToStdWstring()));

	std::string gpl_str;
	char ch;
	while (gpl.get(ch)) {
		gpl_str += ch;
	}

	DialogUtil::ShowTextBox(this, "License", wxstr(gpl_str.size() ? gpl_str : "The COPYING.txt file is not available."));
}
