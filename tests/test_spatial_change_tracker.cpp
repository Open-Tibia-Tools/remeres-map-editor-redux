#include "map/spatial_change_tracker.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace {
	struct Recorder {
		std::vector<SpatialChangeTracker::DirtyArea> areas;

		SpatialChangeTracker::AreaListener listener() {
			return [this](const SpatialChangeTracker::DirtyArea& area) {
				areas.push_back(area);
			};
		}
	};
} // namespace

TEST_CASE("a content change reaches area listeners as a one-tile area", "[change_tracker]") {
	SpatialChangeTracker tracker;
	Recorder recorder;
	tracker.addAreaListener(recorder.listener());

	tracker.markTileContentDirty(Position(100, 200, 7));

	REQUIRE(recorder.areas.size() == 1);
	const auto& area = recorder.areas.front();
	CHECK(area.start_x == 100);
	CHECK(area.end_x == 100);
	CHECK(area.start_y == 200);
	CHECK(area.end_y == 200);
	CHECK(area.z == 7);
	CHECK_FALSE(area.whole_map);
	// It is a redraw as well.
	CHECK(tracker.isChunkDirty(100 >> SpatialChangeTracker::CHUNK_SHIFT, 200 >> SpatialChangeTracker::CHUNK_SHIFT, 7));
}

TEST_CASE("a tile that is only redrawn does not reach area listeners", "[change_tracker]") {
	SpatialChangeTracker tracker;
	Recorder recorder;
	tracker.addAreaListener(recorder.listener());

	// Selection changes swap tiles and mark them like this.
	tracker.markTileDirty(100, 200, 7);
	tracker.markChunkDirty(1, 1, 7);
	tracker.markRegionDirty(0, 0, 10, 10, 7);

	CHECK(recorder.areas.empty());
	CHECK(tracker.hasChanges());
}

TEST_CASE("live editing nodes and whole-map loads reach area listeners", "[change_tracker]") {
	SpatialChangeTracker tracker;
	Recorder recorder;
	tracker.addAreaListener(recorder.listener());

	tracker.markNodeDirty(3, 5, 6);
	tracker.markAllDirty();

	REQUIRE(recorder.areas.size() == 2);
	CHECK(recorder.areas[0].start_x == 12);
	CHECK(recorder.areas[0].end_x == 15);
	CHECK(recorder.areas[0].start_y == 20);
	CHECK(recorder.areas[0].end_y == 23);
	CHECK(recorder.areas[0].z == 6);
	CHECK(recorder.areas[1].whole_map);
}

TEST_CASE("a whole-map tool reaches area listeners without forcing a full redraw", "[change_tracker]") {
	SpatialChangeTracker tracker;
	Recorder recorder;
	tracker.addAreaListener(recorder.listener());

	tracker.markMapContentChanged();

	REQUIRE(recorder.areas.size() == 1);
	CHECK(recorder.areas[0].whole_map);
	CHECK_FALSE(tracker.isAllDirty());
}

TEST_CASE("area listeners keep hearing changes after the renderer drains the chunks", "[change_tracker]") {
	SpatialChangeTracker tracker;
	Recorder recorder;
	tracker.addAreaListener(recorder.listener());

	tracker.markTileContentDirty(Position(1, 1, 7));
	(void)tracker.takeDirtyChunks();
	tracker.markTileContentDirty(Position(2, 2, 7));

	REQUIRE(recorder.areas.size() == 2);
	CHECK(recorder.areas[0].start_x == 1);
	CHECK(recorder.areas[1].start_x == 2);
}

TEST_CASE("invalid floors are ignored and removed listeners stay silent", "[change_tracker]") {
	SpatialChangeTracker tracker;
	Recorder recorder;
	const uint32_t id = tracker.addAreaListener(recorder.listener());

	tracker.markTileContentDirty(Position(1, 1, -1));
	tracker.markTileContentDirty(Position(1, 1, MAP_LAYERS));
	CHECK(recorder.areas.empty());

	tracker.removeAreaListener(id);
	tracker.markTileContentDirty(Position(1, 1, 7));
	CHECK(recorder.areas.empty());
}
