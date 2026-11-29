//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_STATUS_MANAGER_H_
#define RME_STATUS_MANAGER_H_

#include "app/main.h"
#include <chrono>

class StatusManager {
public:
	void SetTitle(const wxString& title);
	void UpdateTitle();
	void SetStatusText(const wxString& text, int field = 1, int duration_ms = 3500);
	bool HasActiveMessage() const;
	// Clears field 1 and its expiry, so the hover status returns at once, but only while `text` is
	// still the active message: a newer message from someone else stays.
	void ClearMessage(const wxString& text);
	// Shows the Autoborder state in its own status bar field.
	void UpdateAutoborderIndicator();
	static wxString AutoborderStatusLabel();

private:
	std::chrono::steady_clock::time_point message_expiry_{};
	wxString message_text_;
};

extern StatusManager g_status;

#endif
