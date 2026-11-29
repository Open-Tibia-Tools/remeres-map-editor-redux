#include "ui/welcome/startup_card.h"

#include "ui/theme.h"

StartupCardPanel::StartupCardPanel(wxWindow* parent, const wxString& title, bool compact) :
    wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxCLIP_CHILDREN | wxFULL_REPAINT_ON_RESIZE),
    m_title(title),
    m_compact(compact)
{
#ifdef __WXMSW__
    SetDoubleBuffered(true);
#endif
    SetBackgroundStyle(wxBG_STYLE_PAINT);
	SetBackgroundColour(Theme::Get(Theme::Role::RaisedSurface));
	SetForegroundColour(Theme::Get(Theme::Role::Text));

	auto* root_sizer = new wxBoxSizer(wxVERTICAL);
    const int body_padding = FromDIP(m_compact ? 8 : 12);

	if (!m_title.empty()) {
        auto* title_row = new wxBoxSizer(wxHORIZONTAL);

		m_title_label = new wxStaticText(this, wxID_ANY, m_title);
		m_title_label->SetFont(Theme::GetFont(9, true));
		m_title_label->SetForegroundColour(Theme::Get(Theme::Role::Text));
		m_title_label->SetBackgroundColour(GetBackgroundColour());
        title_row->Add(m_title_label, wxSizerFlags(1).CenterVertical());

        m_header_right_sizer = new wxBoxSizer(wxHORIZONTAL);
        title_row->Add(m_header_right_sizer, wxSizerFlags().CenterVertical());

        root_sizer->Add(title_row, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxTOP, body_padding));

        m_separator = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(-1, FromDIP(1)));
        m_separator->SetBackgroundColour(Theme::Get(Theme::Role::Border));
        root_sizer->Add(m_separator, wxSizerFlags().Expand().Border(wxALL, FromDIP(8)));
	}

	m_body_sizer = new wxBoxSizer(wxVERTICAL);
	root_sizer->Add(m_body_sizer, wxSizerFlags(1).Expand().Border(m_title.empty() ? wxALL : (wxLEFT | wxRIGHT | wxBOTTOM), body_padding));

	SetSizer(root_sizer);
	Bind(wxEVT_PAINT, &StartupCardPanel::OnPaint, this);
}

void StartupCardPanel::RefreshTheme()
{
    SetBackgroundColour(Theme::Get(Theme::Role::RaisedSurface));
    SetForegroundColour(Theme::Get(Theme::Role::Text));
    if (m_title_label) {
        m_title_label->SetForegroundColour(Theme::Get(Theme::Role::Text));
        m_title_label->SetBackgroundColour(Theme::Get(Theme::Role::RaisedSurface));
    }
    if (m_separator) {
        m_separator->SetBackgroundColour(Theme::Get(Theme::Role::Border));
    }
    Refresh();
}

void StartupCardPanel::OnPaint(wxPaintEvent& WXUNUSED(event)) {
	wxAutoBufferedPaintDC dc(this);
    const wxColour parent_bg = GetParent() ? GetParent()->GetBackgroundColour() : Theme::Get(Theme::Role::PanelBackground);
    dc.SetBackground(wxBrush(parent_bg));
    dc.Clear();

	const wxRect rect = GetClientRect().Deflate(1);
	dc.SetPen(wxPen(Theme::Get(Theme::Role::Border)));
	dc.SetBrush(wxBrush(Theme::Get(Theme::Role::RaisedSurface)));
    dc.DrawRoundedRectangle(rect, FromDIP(8));
}
