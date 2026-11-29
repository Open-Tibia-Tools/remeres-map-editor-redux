//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/managers/status_manager.h"
#include "ui/autoborder_ui_state.h"
#include "ui/gui.h"
#include "editor/editor_tabs.h"
#include "app/settings.h"

StatusManager g_status;

void StatusManager::SetStatusText(const wxString& text, int field, int duration_ms) {
	if (g_gui.root) {
		g_gui.root->SetStatusText(text, field);
	}
	if (field == 1) {
		// Any write to field 1 replaces the message ClearMessage may clear.
		message_text_ = duration_ms > 0 ? text : wxString();
		if (duration_ms > 0) {
			message_expiry_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(duration_ms);
		} else {
			message_expiry_ = {};
		}
	}
}

void StatusManager::ClearMessage(const wxString& text) {
	if (!HasActiveMessage() || message_text_ != text) {
		return;
	}
	if (g_gui.root) {
		g_gui.root->SetStatusText(wxEmptyString, 1);
	}
	message_expiry_ = {};
	message_text_.clear();
}

bool StatusManager::HasActiveMessage() const {
	return std::chrono::steady_clock::now() < message_expiry_;
}

wxString StatusManager::AutoborderStatusLabel() {
	return wxstr(rme::ui::AutoborderStatusLabel(g_settings.getBoolean(Config::USE_AUTOMAGIC)));
}

void StatusManager::UpdateAutoborderIndicator() {
	if (g_gui.root) {
		g_gui.root->SetStatusText(AutoborderStatusLabel(), 4);
	}
}

void StatusManager::SetTitle(const wxString& title) {
	if (g_gui.root == nullptr) {
		return;
	}

#ifdef NIGHTLY_BUILD
	#ifdef SVN_BUILD
		#define TITLE_APPEND (wxString(" (Nightly Build #") << std::to_string(SVN_BUILD) << ")")
	#else
		#define TITLE_APPEND (wxString(" (Nightly Build)"))
	#endif
#else
	#ifdef SVN_BUILD
		#define TITLE_APPEND (wxString(" (Build #") << std::to_string(SVN_BUILD) << ")")
	#else
		#define TITLE_APPEND (wxString(""))
	#endif
#endif

#ifdef __EXPERIMENTAL__
	if (!title.empty()) {
        g_gui.root->SetTitle(title + " - " + __W_RME_APPLICATION_NAME__ + " BETA" + TITLE_APPEND);
	} else {
        g_gui.root->SetTitle(__W_RME_APPLICATION_NAME__ + " BETA" + TITLE_APPEND);
	}
#elif __SNAPSHOT__
	if (!title.empty()) {
        g_gui.root->SetTitle(title + " - " + __W_RME_APPLICATION_NAME__ + " - SNAPSHOT" + TITLE_APPEND);
	} else {
        g_gui.root->SetTitle(__W_RME_APPLICATION_NAME__ + " - SNAPSHOT" + TITLE_APPEND);
	}
#else
	if (!title.empty()) {
        g_gui.root->SetTitle(title + " - " + __W_RME_APPLICATION_NAME__ + TITLE_APPEND);
	} else {
        g_gui.root->SetTitle(__W_RME_APPLICATION_NAME__ + TITLE_APPEND);
	}
#endif
}

void StatusManager::UpdateTitle() {
	if (g_gui.tabbook && g_gui.tabbook->GetTabCount() > 0) {
		SetTitle(g_gui.tabbook->GetCurrentTab()->GetTitle());
		for (int idx = 0; idx < g_gui.tabbook->GetTabCount(); ++idx) {
			EditorTab* tab = g_gui.tabbook->GetTab(idx);
			if (tab) {
				g_gui.tabbook->SetTabLabel(idx, tab->GetTitle());
			}
		}
	} else {
		SetTitle("");
	}
}
