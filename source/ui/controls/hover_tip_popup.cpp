//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/controls/hover_tip_popup.h"

#include "ui/theme.h"

#include <wx/display.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include <algorithm>

namespace {

	constexpr int kPaddingDip = 6;
	constexpr int kOffsetDip = 16;
	constexpr int kWrapDip = 360;

} // namespace

HoverTipPopup::HoverTipPopup(wxWindow* parent) :
	wxPopupWindow(parent, wxBORDER_SIMPLE) {
	SetBackgroundColour(Theme::Get(Theme::Role::TooltipBg));
	label_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
	label_->SetForegroundColour(Theme::Get(Theme::Role::TooltipBodyText));
	label_->SetBackgroundColour(Theme::Get(Theme::Role::TooltipBg));
	label_->SetFont(Theme::GetFont(9));

	auto* sizer = new wxBoxSizer(wxVERTICAL);
	sizer->Add(label_, wxSizerFlags().Border(wxALL, FromDIP(kPaddingDip)));
	SetSizer(sizer);
}

void HoverTipPopup::ShowAt(std::string_view text, const wxPoint& screen_point) {
	// SetLabelText: brush and item names may contain '&', which SetLabel takes as a mnemonic.
	label_->SetLabelText(wxstr(text));
	label_->Wrap(FromDIP(kWrapDip));
	GetSizer()->Fit(this);

	// Below-right of the pointer, flipped to the other side when it would leave the display.
	const wxSize size = GetSize();
	const int offset = FromDIP(kOffsetDip);
	wxPoint position(screen_point.x + offset, screen_point.y + offset);
	const int display_index = wxDisplay::GetFromPoint(screen_point);
	if (display_index != wxNOT_FOUND) {
		const wxRect area = wxDisplay(static_cast<unsigned int>(display_index)).GetClientArea();
		if (position.x + size.x > area.GetRight()) {
			position.x = screen_point.x - offset - size.x;
		}
		if (position.y + size.y > area.GetBottom()) {
			position.y = screen_point.y - offset - size.y;
		}
		position.x = std::clamp(position.x, area.GetLeft(), std::max(area.GetLeft(), area.GetRight() - size.x));
		position.y = std::clamp(position.y, area.GetTop(), std::max(area.GetTop(), area.GetBottom() - size.y));
	}
	Move(position);
	if (!IsShown()) {
		Show();
	}
}

void HoverTipPopup::HideTip() {
	if (IsShown()) {
		Hide();
	}
}
