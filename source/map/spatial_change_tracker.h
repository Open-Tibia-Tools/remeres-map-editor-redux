//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_MAP_SPATIAL_CHANGE_TRACKER_H_
#define RME_MAP_SPATIAL_CHANGE_TRACKER_H_

#include "app/definitions.h"
#include "map/position.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_set>
#include <vector>

/// Coordinate of a 16x16 macro-chunk on floor z
struct ChunkCoord {
	int32_t cx = 0;
	int32_t cy = 0;
	int32_t z = 0;

	constexpr bool operator==(const ChunkCoord& other) const noexcept = default;
	constexpr auto operator<=>(const ChunkCoord& other) const noexcept = default;
};

struct ChunkCoordHash {
	size_t operator()(const ChunkCoord& c) const noexcept {
		size_t h1 = std::hash<int32_t>{}(c.cx);
		size_t h2 = std::hash<int32_t>{}(c.cy);
		size_t h3 = std::hash<int32_t>{}(c.z);
		return h1 ^ (h2 << 1) ^ (h3 << 2);
	}
};



class SpatialChangeTracker {
public:
	static constexpr int32_t CHUNK_SIZE = 16;
	static constexpr int32_t CHUNK_SHIFT = 4;
	static constexpr int32_t NODE_SIZE = 4;
	static constexpr int32_t NODE_SHIFT = 2;

	SpatialChangeTracker() = default;
	~SpatialChangeTracker();

	// Non-copyable, movable
	SpatialChangeTracker(const SpatialChangeTracker&) = delete;
	SpatialChangeTracker& operator=(const SpatialChangeTracker&) = delete;
	SpatialChangeTracker(SpatialChangeTracker&& other) noexcept;
	SpatialChangeTracker& operator=(SpatialChangeTracker&& other) noexcept;

	// Invalidation marking methods
	void markTileDirty(int32_t x, int32_t y, int32_t z);
	void markTileDirty(const Position& pos) {
		markTileDirty(pos.x, pos.y, pos.z);
	}
	/// A tile whose content (items, flags, house) changed, as opposed to one that
	/// is only redrawn, e.g. for a selection change. Marks it dirty and tells the
	/// area listeners.
	void markTileContentDirty(const Position& pos);
	/// Whole-map tools that change tiles in place, without actions (borderize or
	/// clean the map, import): tells the area listeners that anything may have
	/// changed. Redrawing stays with the tool, as before.
	void markMapContentChanged();
	void markNodeDirty(int32_t nx, int32_t ny, int32_t z);
	void markChunkDirty(int32_t cx, int32_t cy, int32_t z);
	void markRegionDirty(int32_t start_x, int32_t start_y, int32_t end_x, int32_t end_y, int32_t z);
	void markAllDirty();

	// Queries
	[[nodiscard]] bool hasChanges() const noexcept {
		return all_dirty_ || !dirty_chunks_.empty();
	}
	[[nodiscard]] bool isAllDirty() const noexcept {
		return all_dirty_;
	}
	[[nodiscard]] uint64_t getGeneration() const noexcept {
		return generation_;
	}
	[[nodiscard]] bool isChunkDirty(int32_t cx, int32_t cy, int32_t z) const noexcept;
	[[nodiscard]] const std::unordered_set<ChunkCoord, ChunkCoordHash>& getDirtyChunks() const noexcept {
		return dirty_chunks_;
	}

	// Drain / reset methods for consumers (e.g. ChunkCacheManager, MinimapManager)
	void clearDirty() noexcept;
	[[nodiscard]] std::unordered_set<ChunkCoord, ChunkCoordHash> takeDirtyChunks() noexcept;

	// Listener registration
    struct LifetimeToken {
        SpatialChangeTracker* tracker = nullptr;
    };
    using InvalidationListener = std::function<void(const SpatialChangeTracker&)>;
	using RegionInvalidationListener
		= std::function<void(int32_t min_cx, int32_t min_cy, int32_t max_cx, int32_t max_cy, int32_t z, bool all_dirty)>;

	uint32_t addListener(InvalidationListener listener);
	void removeListener(uint32_t listener_id);

	uint32_t addRegionListener(RegionInvalidationListener listener);
	void removeRegionListener(uint32_t listener_id);

	/// A changed area in tiles, inclusive on both ends; whole_map when anything may have changed.
	struct DirtyArea {
		int32_t start_x = 0;
		int32_t start_y = 0;
		int32_t end_x = 0;
		int32_t end_y = 0;
		int32_t z = 0;
		bool whole_map = false;
	};
	/// For consumers of content changes (the renderer drains the chunks instead):
	/// called by markTileContentDirty, markMapContentChanged, markNodeDirty (live
	/// editing) and markAllDirty, never for a tile that is only redrawn.
	using AreaListener = std::function<void(const DirtyArea&)>;
	uint32_t addAreaListener(AreaListener listener);
	void removeAreaListener(uint32_t listener_id);

    // Non-owning observer handle: SpatialChangeTracker is the sole owner of lifetime_token_;
    // shared_ptr is used only so observers can hold a std::weak_ptr to detect destruction or moves without UAF.
    [[nodiscard]] std::weak_ptr<const LifetimeToken> getLifetimeToken() const noexcept {
		return lifetime_token_;
	}

private:
	void notifyListeners();
	void notifyRegionListeners(int32_t min_cx, int32_t min_cy, int32_t max_cx, int32_t max_cy, int32_t z, bool all_dirty);
	void notifyAreaListeners(const DirtyArea& area);

	bool all_dirty_ = false;
	uint64_t generation_ = 0;
	std::unordered_set<ChunkCoord, ChunkCoordHash> dirty_chunks_;

	struct ListenerEntry {
		uint32_t id;
		InvalidationListener callback;
	};
	struct RegionListenerEntry {
		uint32_t id;
		RegionInvalidationListener callback;
	};
	std::vector<ListenerEntry> listeners_;
	std::vector<RegionListenerEntry> region_listeners_;

	struct AreaListenerEntry {
		uint32_t id;
		AreaListener callback;
	};
	std::vector<AreaListenerEntry> area_listeners_;
	uint32_t next_listener_id_ = 1;
    // Solely owned by this tracker; shared_ptr exists solely so std::weak_ptr observers can detect destruction or moves.
    std::shared_ptr<LifetimeToken> lifetime_token_ = std::make_shared<LifetimeToken>(LifetimeToken {this});
};

#endif
