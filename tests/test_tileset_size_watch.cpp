#include "palette/controls/tileset_size_watch.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("a tileset that changed size asks for one rebuild outside painting", "[palette]") {
	TilesetSizeWatch watch(10);
	REQUIRE_FALSE(watch.NeedsRebuild(10)); // unchanged: nothing to do

	REQUIRE(watch.NeedsRebuild(11)); // grew: queue one rebuild
	REQUIRE_FALSE(watch.NeedsRebuild(11)); // later paints wait for it
	REQUIRE_FALSE(watch.NeedsRebuild(12)); // also when it grew again meanwhile

	watch.Rebuilt(12);
	REQUIRE_FALSE(watch.NeedsRebuild(12));
	REQUIRE(watch.NeedsRebuild(9)); // shrank: rebuilt again
}

TEST_CASE("a rebuild for another reason clears a queued one", "[palette]") {
	TilesetSizeWatch watch(3);
	REQUIRE(watch.NeedsRebuild(4));
	watch.Rebuilt(4); // e.g. the filter changed and the list was rebuilt anyway
	REQUIRE_FALSE(watch.NeedsRebuild(4));
	REQUIRE(watch.NeedsRebuild(5));
}
