#ifndef RME_STARTUP_INFO_PANEL_H_
#define RME_STARTUP_INFO_PANEL_H_

#include <optional>
#include <vector>

#include <wx/scrolwin.h>
#include <wx/wx.h>

#include "ui/welcome/startup_types.h"

class StartupInfoPanel : public wxScrolledWindow {
public:
	explicit StartupInfoPanel(wxWindow* parent);

	void SetFields(const std::vector<StartupInfoField>& fields);
    void RefreshTheme();

private:
    struct FieldRow {
        wxStaticText* value_label = nullptr;
        wxString raw_value;
    };

    void OnSize(wxSizeEvent& event);
    void UpdateWrapping(bool force = false);

    wxBoxSizer* m_content_sizer = nullptr;
    std::vector<StartupInfoField> m_current_fields;
    std::vector<FieldRow> m_rows;
    std::optional<int> m_last_wrap_width;
};

#endif
