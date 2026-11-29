#ifndef RME_TEST_SERVER_TILE_PATCH_WRITER_H_
#define RME_TEST_SERVER_TILE_PATCH_WRITER_H_

#include "test_server/live_patch.h"

#include <span>
#include <string>
#include <vector>

class Map;

namespace TestServer {

	struct TilePatch {
		std::vector<TilePosition> positions;
		// A complete OTBM tree, identifier included: root header, map data and the
		// tile areas of those positions that hold a tile. The others are cleared.
		std::string otbm;
	};

	// The current state of the given tiles, written with the editor's own OTBM
	// tile serializer and split so every request stays well under the server's
	// 1 MiB body limit.
	[[nodiscard]] std::vector<TilePatch> WriteTilePatches(const Map& map, std::span<const TilePosition> positions);

} // namespace TestServer

#endif // RME_TEST_SERVER_TILE_PATCH_WRITER_H_
