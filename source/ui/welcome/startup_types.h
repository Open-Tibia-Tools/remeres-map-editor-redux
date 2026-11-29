#ifndef RME_STARTUP_TYPES_H_
#define RME_STARTUP_TYPES_H_

#include <cstddef>
#include <functional>
#include <string>

#include <wx/colour.h>
#include <wx/string.h>

#include "editor/persistence/map_load_options.h"

class ClientVersion;

struct StartupRecentMapEntry {
	wxString path;
	wxString modified_label;
    bool exists = true;
	bool ephemeral = false;
};

struct StartupConfiguredClientEntry {
	ClientVersion* client = nullptr;
	wxString name;
	wxString client_path;
    bool is_default = false;
};

enum class StartupCompatibilityStatus {
	MissingSelection,
	Compatible,
	ForceRequired,
	Forced,
	MapError,
};

struct StartupLoadRequest {
	wxString map_path;
	MapLoadOptions load_options;
};

struct StartupRecentCallbacks {
    std::function<bool(const wxString&)> remove_recent_file;
    std::function<std::size_t()> clear_missing_recent_files;
};

struct StartupListItem {
	wxString primary_text;
	wxString secondary_text;
    wxString badge_text;
    wxColour badge_colour = wxNullColour;
    wxString tooltip;
	std::string icon_art_id;
	wxColour accent_colour = wxNullColour;
    bool is_muted = false;
};

struct StartupInfoField {
	wxString label;
	wxString value;
	std::string icon_art_id;
	wxColour value_colour = wxNullColour;
	bool separator_after = false;
};

#endif
