#include "ui/welcome/startup_info_panel.h"

#include <algorithm>
#include <vector>

#include "ui/theme.h"
#include "ui/welcome/startup_value_fit.h"
#include "util/image_manager.h"

StartupInfoPanel::StartupInfoPanel(wxWindow* parent) :
    wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE)
{
    SetBackgroundColour(parent ? parent->GetBackgroundColour() : Theme::Get(Theme::Role::RaisedSurface));
    SetForegroundColour(Theme::Get(Theme::Role::Text));
    SetScrollRate(0, FromDIP(14));
    ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_DEFAULT);

    m_content_sizer = new wxBoxSizer(wxVERTICAL);
	SetSizer(m_content_sizer);

	Bind(wxEVT_SIZE, &StartupInfoPanel::OnSize, this);
}

void StartupInfoPanel::RefreshTheme()
{
    const wxColour bg = GetParent() ? GetParent()->GetBackgroundColour() : Theme::Get(Theme::Role::RaisedSurface);
    SetBackgroundColour(bg);
    SetForegroundColour(Theme::Get(Theme::Role::Text));
    SetFields(m_current_fields);
}

void StartupInfoPanel::SetFields(const std::vector<StartupInfoField>& fields) {
    m_current_fields = fields;
	Freeze();
	m_content_sizer->Clear(true);
    m_rows.clear();
    m_last_wrap_width.reset();

    const wxColour bg = GetParent() ? GetParent()->GetBackgroundColour() : Theme::Get(Theme::Role::RaisedSurface);
    const wxColour subtle_fg = Theme::Get(Theme::Role::TextSubtle);

    for (const auto& field : m_current_fields) {
        auto* row_sizer = new wxBoxSizer(wxHORIZONTAL);

        auto* icon = new wxStaticBitmap(this, wxID_ANY, IMAGE_MANAGER.GetBitmapBundle(field.icon_art_id, subtle_fg));
        row_sizer->Add(icon, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(6)));

        auto* label = new wxStaticText(this, wxID_ANY, field.label, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE | wxALIGN_LEFT);
		label->SetFont(Theme::GetFont(8, false));
        label->SetForegroundColour(subtle_fg);
        label->SetBackgroundColour(bg);
        label->SetMinSize(wxSize(FromDIP(108), -1));
        row_sizer->Add(label, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(8)));

		const wxString display_value = field.value.empty() ? wxString("-") : field.value;
        auto* value = new wxStaticText(this, wxID_ANY, wxEmptyString);
        value->SetFont(Theme::GetFont(9, true));
		value->SetForegroundColour(field.value_colour.IsOk() ? field.value_colour : Theme::Get(Theme::Role::Text));
        value->SetBackgroundColour(bg);
        value->SetMinSize(wxSize(FromDIP(40), -1));
        row_sizer->Add(value, wxSizerFlags(1).CenterVertical());

        m_rows.push_back({value, display_value});
        m_content_sizer->Add(row_sizer, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(5)));

		if (field.separator_after) {
			auto* separator = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(-1, FromDIP(1)));
			separator->SetBackgroundColour(Theme::Get(Theme::Role::Border));
            m_content_sizer->Add(separator, wxSizerFlags().Expand().Border(wxTOP | wxBOTTOM, FromDIP(6)));
		}
	}

	Thaw();
    UpdateWrapping(true);
    Scroll(0, 0);
    Refresh();
}

void StartupInfoPanel::OnSize(wxSizeEvent& event) {
    UpdateWrapping(false);
    event.Skip();
}

void StartupInfoPanel::UpdateWrapping(bool force)
{
    const int client_width = GetClientSize().GetWidth();
    const int fixed_label_width = FromDIP(16 + 6 + 108 + 8);
    if (client_width <= 0) {
        m_last_wrap_width.reset();
        wxClientDC dc(this);
        dc.SetFont(Theme::GetFont(9, true));
        const int init_width = FromDIP(140);
        for (const auto& row : m_rows) {
            if (!row.value_label) {
                continue;
            }
            const wxString fitted = wxControl::Ellipsize(row.raw_value, dc, wxELLIPSIZE_MIDDLE, init_width, wxELLIPSIZE_FLAGS_EXPAND_TABS);
            row.value_label->SetLabelText(fitted);
            row.value_label->SetToolTip(fitted != row.raw_value ? row.raw_value : wxString());
        }
        return;
    }

    const int wrap_width = std::max(client_width - fixed_label_width - FromDIP(4), FromDIP(80));
    if (!force && m_last_wrap_width == wrap_width) {
        return;
    }
    m_last_wrap_width = wrap_width;

    wxClientDC dc(this);
    dc.SetFont(Theme::GetFont(9, true));

    std::vector<int> token_widths;
    for (const auto& row : m_rows) {
        if (!row.value_label) {
            continue;
        }

        token_widths.clear();
        size_t start = 0;
        while (start < row.raw_value.length()) {
            const size_t sep = row.raw_value.find_first_of(" \t\r\n", start);
            const size_t len = (sep == wxString::npos) ? (row.raw_value.length() - start) : (sep - start);
            if (len > 0) {
                token_widths.push_back(dc.GetTextExtent(row.raw_value.Mid(start, len)).GetWidth());
            }
            if (sep == wxString::npos) {
                break;
            }
            start = sep + 1;
        }

        if (rme::ui::welcome::DecideStartupValueFit(token_widths, wrap_width) == rme::ui::welcome::StartupValueFitMode::EllipsizeMiddle) {
            const wxString fitted = wxControl::Ellipsize(row.raw_value, dc, wxELLIPSIZE_MIDDLE, wrap_width, wxELLIPSIZE_FLAGS_EXPAND_TABS);
            row.value_label->SetLabelText(fitted);
            row.value_label->SetToolTip(fitted != row.raw_value ? row.raw_value : wxString());
        } else {
            row.value_label->SetLabelText(row.raw_value);
            row.value_label->Wrap(wrap_width);
            row.value_label->SetToolTip(wxEmptyString);
        }
        row.value_label->InvalidateBestSize();
    }

    Layout();
    FitInside();
}
