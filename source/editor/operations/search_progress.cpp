//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "editor/operations/search_progress.h"

#include <algorithm>
#include <format>
#include <utility>

SearchProgress::SearchProgress(bool allowed, std::string title) :
	allowed(allowed), title(std::move(title)) { }

bool SearchProgress::Tick(std::string_view phase, size_t done, size_t total) {
	if (!allowed) {
		return true;
	}
	const auto now = Clock::now();
	if (now - last_update < std::chrono::milliseconds(100)) {
		return true;
	}
	last_update = now;
	if (!bar) {
		if (now - started < std::chrono::milliseconds(250)) {
			return true;
		}
		bar.emplace(wxstr(std::string(phase)), true, wxstr(title));
	}
	const wxString text = wxstr(std::format("{} {}", phase, done));
	if (total > 0) {
		// Never report 100% here: SetLoadDone(100) destroys the bar, and only Finish()/
		// ~ScopedLoadingBar may end the operation (one broadcast, no stuck live clients).
		const size_t percent = std::min<size_t>(99, done * 100 / total);
		g_gui.SetLoadDone(static_cast<int32_t>(percent), text);
	} else {
		g_gui.SetLoadText(text);
	}
	return !g_gui.WasLoadCancelled();
}

void SearchProgress::Finish() {
	bar.reset();
}
