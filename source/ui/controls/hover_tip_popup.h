//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_CONTROLS_HOVER_TIP_POPUP_H_
#define RME_UI_CONTROLS_HOVER_TIP_POPUP_H_

#include <wx/popupwin.h>

#include <string_view>

class wxStaticText;

// A small themed tooltip window shown beside the pointer. It never takes focus; it is placed
// below-right of the pointer, so the window under the pointer keeps the mouse. Its owner hides it.
class HoverTipPopup : public wxPopupWindow {
public:
	explicit HoverTipPopup(wxWindow* parent);

	// Shows `text` (one entry per line) below-right of `screen_point`, kept on that display.
	void ShowAt(std::string_view text, const wxPoint& screen_point);
	void HideTip();

private:
	wxStaticText* label_ = nullptr;
};

#endif
