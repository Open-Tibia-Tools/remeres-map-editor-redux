#include "test_server/live_patch.h"

#include <format>
#include <tuple>

#include <nlohmann/json.hpp>

namespace TestServer {

	std::strong_ordering TilePosition::operator<=>(const TilePosition& other) const noexcept {
		const auto key = [](const TilePosition& p) {
			return std::tuple { p.z, p.x >> 8, p.y >> 8, p.x, p.y };
		};
		return key(*this) <=> key(other);
	}

	void DirtyTileSet::addArea(int32_t start_x, int32_t start_y, int32_t end_x, int32_t end_y, int32_t z) {
		if (restart_needed) {
			return;
		}

		const int64_t area = (static_cast<int64_t>(end_x) - start_x + 1) * (static_cast<int64_t>(end_y) - start_y + 1);
		if (area <= 0 || area > static_cast<int64_t>(MAX_TILES)) {
			overflow();
			return;
		}

		for (int32_t x = start_x; x <= end_x; ++x) {
			for (int32_t y = start_y; y <= end_y; ++y) {
				tiles.insert(TilePosition { .x = x, .y = y, .z = z });
			}
		}
		if (tiles.size() > MAX_TILES) {
			overflow();
		}
	}

	void DirtyTileSet::addWholeMap() {
		overflow();
	}

	void DirtyTileSet::overflow() {
		restart_needed = true;
		tiles.clear();
	}

	std::vector<TilePosition> DirtyTileSet::take() {
		std::vector<TilePosition> result(tiles.begin(), tiles.end());
		tiles.clear();
		return result;
	}

	nlohmann::json BuildStartPositionRequest(std::string_view token, const TilePosition& position) {
		return {
			{ "type", "editor_start_position" },
			{ "token", token },
			{ "position", { position.x, position.y, position.z } },
		};
	}

	nlohmann::json BuildMapPatchRequest(std::string_view token, std::span<const TilePosition> positions, std::string_view otbm_base64) {
		nlohmann::json list = nlohmann::json::array();
		for (const TilePosition& position : positions) {
			list.push_back({ position.x, position.y, position.z });
		}
		return {
			{ "type", "editor_map_patch" },
			{ "token", token },
			{ "positions", std::move(list) },
			{ "otbm", otbm_base64 },
		};
	}

	ServerReply ParseServerReply(long http_status, std::string_view body) {
		// The server's editor link answers "did not answer in time" with this code.
		constexpr int GAME_TIMEOUT_CODE = 13;

		ServerReply reply;
		const nlohmann::json data = nlohmann::json::parse(body, nullptr, false);
		if (!data.is_object()) {
			reply.error = http_status == 0 ? "The test server did not answer." : std::format("The test server answered HTTP {} without JSON.", http_status);
			reply.retry = true;
			return reply;
		}

		// Read field by field with type checks: json::value() throws on a field of
		// another type, and this runs where nothing catches it.
		const auto count = [&data](const char* key) -> uint32_t {
			const auto it = data.find(key);
			return it != data.end() && it->is_number_unsigned() ? it->get<uint32_t>() : 0u;
		};
		const auto text = [&data](const char* key, std::string fallback) {
			const auto it = data.find(key);
			return it != data.end() && it->is_string() ? it->get<std::string>() : fallback;
		};

		reply.replaced = count("replaced");
		reply.cleared = count("cleared");
		reply.kept_items = count("keptItems");

		if (const auto code = data.find("errorCode"); code != data.end()) {
			reply.error = text("errorMessage", "The test server refused the request.");
			reply.retry = code->is_number_integer() && code->get<int64_t>() == GAME_TIMEOUT_CODE;
		} else if (data.contains("error")) {
			reply.error = text("error", "The test server refused the request.");
		} else if (http_status != 200) {
			reply.error = std::format("The test server answered HTTP {}.", http_status);
		}
		reply.ok = reply.error.empty();
		return reply;
	}

} // namespace TestServer
