#ifndef RME_STARTUP_CARD_H_
#define RME_STARTUP_CARD_H_

#include <wx/dcbuffer.h>
#include <wx/wx.h>

class StartupCardPanel : public wxPanel {
public:
	StartupCardPanel(wxWindow* parent, const wxString& title, bool compact = false);

	wxSizer* GetBodySizer() const {
		return m_body_sizer;
	}

    wxBoxSizer* GetHeaderRightSizer() const
    {
        return m_header_right_sizer;
    }

    void RefreshTheme();

private:
	void OnPaint(wxPaintEvent& event);

	wxString m_title;
	bool m_compact = false;
	wxStaticText* m_title_label = nullptr;
    wxBoxSizer* m_header_right_sizer = nullptr;
    wxPanel* m_separator = nullptr;
	wxBoxSizer* m_body_sizer = nullptr;
};

#endif
