//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_CONTROLS_TILESET_SIZE_WATCH_H_
#define RME_PALETTE_CONTROLS_TILESET_SIZE_WATCH_H_

#include <cstddef>

// Notices a tileset whose brush count changed since the brush list was last built. A paint only
// asks; the list is rebuilt outside the paint (the grid queues it), so painting never rebuilds it.
class TilesetSizeWatch {
public:
	explicit TilesetSizeWatch(std::size_t built_size) noexcept :
		built(built_size) { }

	// True once per change: the caller queues one rebuild. Later asks wait for Rebuilt.
	[[nodiscard]] bool NeedsRebuild(std::size_t current_size) noexcept {
		if (queued || current_size == built) {
			return false;
		}
		queued = true;
		return true;
	}

	// The brush list was rebuilt for a tileset of `current_size` brushes.
	void Rebuilt(std::size_t current_size) noexcept {
		built = current_size;
		queued = false;
	}

private:
	std::size_t built;
	bool queued = false;
};

#endif
