//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_EDITOR_OPERATIONS_SEARCH_PROGRESS_H_
#define RME_EDITOR_OPERATIONS_SEARCH_PROGRESS_H_

#include "ui/gui.h"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

// Opens a cancellable progress bar only when a selection operation runs long, and throttles its
// updates. The bar is app-modal, so local input cannot edit the map while it pumps events, but a
// live server still receives remote edits through those pumps, so callers must refetch tiles by
// position instead of holding a Tile* across a tick. A live client gets no bar at all (allowed =
// false): pumping socket events there could close the editor under us.
class SearchProgress {
public:
	SearchProgress(bool allowed, std::string title);

	// Returns false once the user cancelled.
	bool Tick(std::string_view phase, size_t done, size_t total);

	// Closing the bar also finishes the live-server operation (see LoadingManager::DestroyLoadBar).
	void Finish();

private:
	using Clock = std::chrono::steady_clock;

	const bool allowed;
	const std::string title;
	const Clock::time_point started = Clock::now();
	Clock::time_point last_update = started;
	std::optional<ScopedLoadingBar> bar;
};

#endif
