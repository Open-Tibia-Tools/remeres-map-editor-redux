#ifndef RME_TEST_SERVER_LIVE_PATCH_H_
#define RME_TEST_SERVER_LIVE_PATCH_H_

#include <compare>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

// Live map patches for a running test server: which tiles changed, and the
// editor-link requests that carry them (see the server's session/README.md,
// "Editor link"). Free of wxWidgets and of the map, so it can be unit-tested.
namespace TestServer {

	struct TilePosition {
		int32_t x = 0;
		int32_t y = 0;
		int32_t z = 0;

		// Patch order: by floor, then by 256x256 tile area, so the OTBM writer opens
		// as few tile-area nodes as possible.
		[[nodiscard]] std::strong_ordering operator<=>(const TilePosition& other) const noexcept;
		[[nodiscard]] bool operator==(const TilePosition& other) const noexcept = default;
	};

	// Tiles changed since the last patch. A change larger than MAX_TILES, or one
	// that covers the whole map (a reload), cannot be sent tile by tile: the set
	// then asks for a restart of the test instead.
	class DirtyTileSet {
	public:
		static constexpr size_t MAX_TILES = 200'000;

		// Inclusive area on one floor.
		void addArea(int32_t start_x, int32_t start_y, int32_t end_x, int32_t end_y, int32_t z);
		void addWholeMap();

		[[nodiscard]] bool empty() const noexcept {
			return tiles.empty();
		}
		[[nodiscard]] bool needsRestart() const noexcept {
			return restart_needed;
		}

		// The changed tiles in patch order; the set is empty afterwards.
		[[nodiscard]] std::vector<TilePosition> take();

	private:
		void overflow();

		std::set<TilePosition> tiles;
		bool restart_needed = false;
	};

	[[nodiscard]] nlohmann::json BuildStartPositionRequest(std::string_view token, const TilePosition& position);
	[[nodiscard]] nlohmann::json BuildMapPatchRequest(std::string_view token, std::span<const TilePosition> positions, std::string_view otbm_base64);

	struct ServerReply {
		bool ok = false;
		// The request did not get through (no answer, a timeout): sending it again
		// can help. A patch the server read and partly refused is not retried.
		bool retry = false;
		std::string error;
		uint32_t replaced = 0;
		uint32_t cleared = 0;
		uint32_t kept_items = 0;
	};

	// The server reports refused requests as errorCode/errorMessage (like its
	// login API, with HTTP 200) and patch failures as "error".
	[[nodiscard]] ServerReply ParseServerReply(long http_status, std::string_view body);

} // namespace TestServer

#endif // RME_TEST_SERVER_LIVE_PATCH_H_
