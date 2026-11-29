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

void StartupInfoPanel::SetFields(const std::vector<StartupInfoField>& fields) {
	Freeze();
	m_content_sizer->Clear(true);
    m_rows.clear();
    m_last_wrap_width.reset();

    for (const auto& field : fields) {
		auto* field_sizer = new wxBoxSizer(wxVERTICAL);
		auto* label_sizer = new wxBoxSizer(wxHORIZONTAL);

		auto* icon = new wxStaticBitmap(this, wxID_ANY, IMAGE_MANAGER.GetBitmapBundle(field.icon_art_id));
		label_sizer->Add(icon, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(4)));

		auto* label = new wxStaticText(this, wxID_ANY, field.label);
		label->SetFont(Theme::GetFont(8, false));
		label->SetForegroundColour(Theme::Get(Theme::Role::TextSubtle));
		label->SetBackgroundColour(GetBackgroundColour());
		label_sizer->Add(label, wxSizerFlags(1).CenterVertical());
		field_sizer->Add(label_sizer, wxSizerFlags().Border(wxBOTTOM, FromDIP(1)));

		const wxString display_value = field.value.empty() ? wxString("-") : field.value;
        auto* value = new wxStaticText(this, wxID_ANY, wxEmptyString);
        value->SetFont(Theme::GetFont(9, true));
		value->SetForegroundColour(field.value_colour.IsOk() ? field.value_colour : Theme::Get(Theme::Role::Text));
		value->SetBackgroundColour(GetBackgroundColour());
        value->SetMinSize(wxSize(FromDIP(40), -1));
        field_sizer->Add(value, wxSizerFlags().Expand().Border(wxLEFT | wxBOTTOM, FromDIP(18)));
        m_rows.push_back({value, display_value});

        m_content_sizer->Add(field_sizer, wxSizerFlags().Expand());

		if (field.separator_after) {
			auto* separator = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(-1, FromDIP(1)));
			separator->SetBackgroundColour(Theme::Get(Theme::Role::Border));
			m_content_sizer->Add(separator, wxSizerFlags().Expand().Border(wxBOTTOM, FromDIP(6)));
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
    if (client_width <= 0) {
        m_last_wrap_width.reset();
        wxClientDC dc(this);
        dc.SetFont(Theme::GetFont(9, true));
        const int init_width = FromDIP(160);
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

    const int indent = FromDIP(18);
    const int wrap_width = std::max(client_width - indent - FromDIP(6), FromDIP(100));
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
            row.value_label->SetToolTip(row.raw_value);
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
