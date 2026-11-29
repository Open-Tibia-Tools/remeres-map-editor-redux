#ifndef RME_STARTUP_BUTTON_H_
#define RME_STARTUP_BUTTON_H_

#include <cstdint>
#include <string>
#include <string_view>

#include <wx/dcbuffer.h>
#include <wx/wx.h>

enum class StartupButtonVariant {
	Primary,
	Secondary,
};

class StartupButton : public wxControl {
public:
	StartupButton(wxWindow* parent, wxWindowID id, const wxString& label, StartupButtonVariant variant, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize);

    void SetIconAsset(std::string_view asset_id);
    void RefreshTheme();

	wxSize DoGetBestClientSize() const override;

private:
    [[nodiscard]] wxBitmap ResolveIconBitmap(const wxColour& tint) const;
	void OnPaint(wxPaintEvent& event);
	void OnMouse(wxMouseEvent& event);
	void OnMouseCaptureLost(wxMouseCaptureLostEvent& event);

    std::string m_icon_asset_id;
    mutable std::uint32_t m_cached_tint_rgba = 0;
    mutable wxBitmap m_cached_tinted_icon;
	StartupButtonVariant m_variant;
	bool m_hovered = false;
	bool m_pressed = false;
};

#endif
