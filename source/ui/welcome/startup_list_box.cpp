#include "ui/welcome/startup_list_box.h"

#include <algorithm>
#include <array>
#include <format>

#include "ui/theme.h"
#include "ui/theme_contrast.h"
#include "util/image_manager.h"

namespace {

    ThemeRgb ToRgb(const wxColour& colour) noexcept
    {
        return ThemeRgb {
            .r = colour.Red(),
            .g = colour.Green(),
            .b = colour.Blue(),
        };
    }

    wxColour PickSelectionForeground()
    {
        const ThemeRgb bg = ToRgb(Theme::Get(Theme::Role::SelectionFill));
        const std::array<ThemeRgb, 2> candidates {
            ToRgb(Theme::Get(Theme::Role::TextOnAccent)),
            ToRgb(Theme::Get(Theme::Role::Text)),
        };
        const ThemeRgb best = PickBestContrastCandidate(bg, candidates);
        return wxColour(best.r, best.g, best.b);
    }

    wxColour PickContrastText(const wxColour& background)
    {
        const ThemeRgb bg = ToRgb(background);
        const std::array<ThemeRgb, 2> candidates {
            ToRgb(Theme::Get(Theme::Role::TextOnAccent)),
            ToRgb(Theme::Get(Theme::Role::Text)),
        };
        const ThemeRgb best = PickBestContrastCandidate(bg, candidates);
        return wxColour(best.r, best.g, best.b);
    }

} // namespace

StartupListBox::StartupListBox(wxWindow* parent, wxWindowID id) :
	wxVListBox(parent, id, wxDefaultPosition, wxDefaultSize, wxLB_SINGLE | wxBORDER_NONE) {
#ifdef __WXMSW__
    SetDoubleBuffered(true);
#endif
    SetBackgroundColour(Theme::Get(Theme::Role::RaisedSurface));
	SetForegroundColour(Theme::Get(Theme::Role::Text));

    Bind(wxEVT_MOTION, &StartupListBox::OnMouseMove, this);
    Bind(wxEVT_LEAVE_WINDOW, &StartupListBox::OnMouseLeave, this);
    Bind(wxEVT_RIGHT_DOWN, &StartupListBox::OnRightDown, this);
}

void StartupListBox::SetItems(std::vector<StartupListItem> items) {
	m_items = std::move(items);
    m_hovered_index = wxNOT_FOUND;
    SetToolTip(wxEmptyString);
	SetItemCount(m_items.size());
	RefreshAll();
}

const StartupListItem* StartupListBox::GetItem(size_t index) const {
	if (index >= m_items.size()) {
		return nullptr;
	}
	return &m_items[index];
}

void StartupListBox::RefreshTheme()
{
    m_icon_cache.clear();
    SetBackgroundColour(Theme::Get(Theme::Role::RaisedSurface));
    SetForegroundColour(Theme::Get(Theme::Role::Text));
    RefreshAll();
}

void StartupListBox::OnMouseMove(wxMouseEvent& event)
{
    const int hit = VirtualHitTest(event.GetPosition().y);
    if (hit != m_hovered_index) {
        const int previous = m_hovered_index;
        m_hovered_index = hit;
        if (previous != wxNOT_FOUND && previous < static_cast<int>(m_items.size())) {
            RefreshRow(static_cast<size_t>(previous));
        }
        if (m_hovered_index != wxNOT_FOUND && m_hovered_index < static_cast<int>(m_items.size())) {
            RefreshRow(static_cast<size_t>(m_hovered_index));
            const wxString& tip = m_items[static_cast<size_t>(m_hovered_index)].tooltip;
            SetToolTip(tip);
        } else {
            SetToolTip(wxEmptyString);
        }
    }
    event.Skip();
}

void StartupListBox::OnMouseLeave(wxMouseEvent& event)
{
    if (m_hovered_index != wxNOT_FOUND) {
        const int previous = m_hovered_index;
        m_hovered_index = wxNOT_FOUND;
        if (previous < static_cast<int>(m_items.size())) {
            RefreshRow(static_cast<size_t>(previous));
        }
    }
    SetToolTip(wxEmptyString);
    event.Skip();
}

void StartupListBox::OnRightDown(wxMouseEvent& event)
{
    const int hit = VirtualHitTest(event.GetPosition().y);
    if (hit != wxNOT_FOUND && hit < static_cast<int>(m_items.size())) {
        if (GetSelection() != hit) {
            SetSelection(hit);
            wxCommandEvent select_event(wxEVT_LISTBOX, GetId());
            select_event.SetEventObject(this);
            select_event.SetInt(hit);
            ProcessWindowEvent(select_event);
        }
    }
    event.Skip();
}

void StartupListBox::OnDrawBackground(wxDC& dc, const wxRect& rect, size_t index) const {
	const bool selected = IsSelected(index);
    const bool hovered = !selected && static_cast<int>(index) == m_hovered_index;
	dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(Theme::Get(Theme::Role::RaisedSurface)));
    dc.DrawRectangle(rect);

    const wxRect card_rect = rect.Deflate(FromDIP(2), FromDIP(2));
	if (selected) {
        dc.SetBrush(wxBrush(Theme::Get(Theme::Role::SelectionFill)));
        dc.DrawRoundedRectangle(card_rect, FromDIP(8));

        wxRect accent_rect = rect.Deflate(FromDIP(4), FromDIP(7));
		accent_rect.SetWidth(FromDIP(4));
		dc.SetBrush(wxBrush(Theme::Get(Theme::Role::PrimaryButton)));
		dc.DrawRoundedRectangle(accent_rect, FromDIP(2));
    } else if (hovered) {
        dc.SetBrush(wxBrush(Theme::Get(Theme::Role::SecondaryButton)));
        dc.DrawRoundedRectangle(card_rect, FromDIP(8));
	}
}

void StartupListBox::OnDrawItem(wxDC& dc, const wxRect& rect, size_t index) const {
	if (index >= m_items.size()) {
		return;
	}

	const auto& item = m_items[index];
	const bool selected = IsSelected(index);
    const wxColour selected_fg = PickSelectionForeground();

	const int icon_size = FromDIP(16);
	const int left_padding = FromDIP(14);
	const int text_x = rect.x + left_padding + icon_size + FromDIP(10);
    const int right_padding = FromDIP(10);

    wxColour icon_tint = Theme::Get(Theme::Role::TextSubtle);
    if (selected) {
        icon_tint = selected_fg;
    } else if (item.is_muted) {
        const ThemeRgb warn_rgb = PickAccessibleForeground(
            ToRgb(Theme::Get(Theme::Role::RaisedSurface)), ToRgb(Theme::Get(Theme::Role::Warning)), ToRgb(Theme::Get(Theme::Role::Error))
        );
        icon_tint = wxColour(warn_rgb.r, warn_rgb.g, warn_rgb.b);
	}

    const wxBitmap icon = GetIconBitmap(item.icon_art_id, icon_tint);
    if (icon.IsOk()) {
        const int icon_y = rect.y + (rect.height - icon.GetHeight()) / 2;
        dc.DrawBitmap(icon, rect.x + left_padding, icon_y, true);
    }

    int badge_width = 0;
    if (!item.badge_text.empty()) {
        dc.SetFont(Theme::GetFont(7, true));
        const wxSize badge_text_size = dc.GetTextExtent(item.badge_text);
        badge_width = badge_text_size.x + FromDIP(12);
        const int badge_height = badge_text_size.y + FromDIP(4);
        const int badge_x = rect.x + rect.width - right_padding - badge_width;
        const int badge_y = rect.y + FromDIP(7);

        const wxColour badge_bg = item.badge_colour.IsOk() ? item.badge_colour : Theme::Get(Theme::Role::SecondaryButton);
        const wxColour badge_fg = PickContrastText(badge_bg);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(badge_bg));
        dc.DrawRoundedRectangle(badge_x, badge_y, badge_width, badge_height, FromDIP(4));
        dc.SetTextForeground(badge_fg);
        dc.DrawText(item.badge_text, badge_x + FromDIP(6), badge_y + FromDIP(2));
    }

    const int primary_available_width
        = std::max(FromDIP(40), rect.width - (text_x - rect.x) - right_padding - (badge_width > 0 ? badge_width + FromDIP(6) : 0));
    const int secondary_available_width = std::max(FromDIP(40), rect.width - (text_x - rect.x) - right_padding);

	dc.SetFont(Theme::GetFont(9, true));
    wxColour primary_colour = Theme::Get(Theme::Role::Text);
    if (selected) {
        primary_colour = selected_fg;
    } else if (item.is_muted) {
        primary_colour = Theme::Get(Theme::Role::TextSubtle);
    } else if (item.accent_colour.IsOk()) {
        primary_colour = item.accent_colour;
    }
	dc.SetTextForeground(primary_colour);
    const wxString primary_text
        = wxControl::Ellipsize(item.primary_text, dc, wxELLIPSIZE_MIDDLE, primary_available_width, wxELLIPSIZE_FLAGS_EXPAND_TABS);
    dc.DrawText(primary_text, text_x, rect.y + FromDIP(7));

	dc.SetFont(Theme::GetFont(8, false));
    wxColour secondary_colour = Theme::Get(Theme::Role::TextSubtle);
    if (selected) {
        secondary_colour = selected_fg;
    } else if (item.is_muted) {
        const ThemeRgb warn_rgb = PickAccessibleForeground(
            ToRgb(Theme::Get(Theme::Role::RaisedSurface)), ToRgb(Theme::Get(Theme::Role::Warning)), ToRgb(Theme::Get(Theme::Role::Error))
        );
        secondary_colour = wxColour(warn_rgb.r, warn_rgb.g, warn_rgb.b);
    }
    dc.SetTextForeground(secondary_colour);
    const wxString secondary_text
        = wxControl::Ellipsize(item.secondary_text, dc, wxELLIPSIZE_MIDDLE, secondary_available_width, wxELLIPSIZE_FLAGS_EXPAND_TABS);
	dc.DrawText(secondary_text, text_x, rect.y + FromDIP(26));
}

wxCoord StartupListBox::OnMeasureItem(size_t WXUNUSED(index)) const {
	return FromDIP(50);
}

wxBitmap StartupListBox::GetIconBitmap(const std::string& art_id, const wxColour& tint) const
{
    if (art_id.empty()) {
        return wxBitmap();
    }

    const std::string key = std::format("{}#{:08X}", art_id, static_cast<uint32_t>(tint.GetRGBA()));
    if (const auto cached = m_icon_cache.find(key); cached != m_icon_cache.end()) {
		return cached->second;
	}

    wxBitmap bitmap = IMAGE_MANAGER.GetBitmap(art_id, FromDIP(wxSize(16, 16)), tint);
    m_icon_cache.emplace(key, bitmap);
	return bitmap;
}
