#include "test_server/live_patch.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

using TestServer::DirtyTileSet;
using TestServer::TilePosition;

TEST_CASE("dirty tiles come out once, without duplicates", "[test_server]") {
	DirtyTileSet dirty;
	dirty.addArea(10, 10, 11, 10, 7);
	dirty.addArea(10, 10, 10, 10, 7);

	const auto tiles = dirty.take();
	REQUIRE(tiles.size() == 2);
	CHECK(tiles[0] == TilePosition { .x = 10, .y = 10, .z = 7 });
	CHECK(tiles[1] == TilePosition { .x = 11, .y = 10, .z = 7 });
	CHECK(dirty.empty());
	CHECK(dirty.take().empty());
}

TEST_CASE("patch order groups floors and 256x256 tile areas", "[test_server]") {
	DirtyTileSet dirty;
	dirty.addArea(300, 5, 300, 5, 7);
	dirty.addArea(5, 300, 5, 300, 7);
	dirty.addArea(6, 5, 6, 5, 7);
	dirty.addArea(5, 5, 5, 5, 6);

	const auto tiles = dirty.take();
	REQUIRE(tiles.size() == 4);
	CHECK(tiles[0].z == 6);
	// floor 7: area (0,0) first, then (0,256), then (256,0)
	CHECK(tiles[1] == TilePosition { .x = 6, .y = 5, .z = 7 });
	CHECK(tiles[2] == TilePosition { .x = 5, .y = 300, .z = 7 });
	CHECK(tiles[3] == TilePosition { .x = 300, .y = 5, .z = 7 });
}

TEST_CASE("a whole-map change or a huge area asks for a restart", "[test_server]") {
	DirtyTileSet whole;
	whole.addArea(1, 1, 1, 1, 7);
	whole.addWholeMap();
	CHECK(whole.needsRestart());
	CHECK(whole.empty());

	DirtyTileSet huge;
	huge.addArea(0, 0, 1000, 1000, 7);
	CHECK(huge.needsRestart());
	CHECK(huge.empty());

	// Once a restart is needed, later tiles are not collected any more.
	huge.addArea(1, 1, 1, 1, 7);
	CHECK(huge.empty());
}

TEST_CASE("requests carry the token and the positions", "[test_server]") {
	const nlohmann::json start = TestServer::BuildStartPositionRequest("t0k", TilePosition { .x = 1, .y = 2, .z = 7 });
	CHECK(start["type"] == "editor_start_position");
	CHECK(start["token"] == "t0k");
	CHECK(start["position"] == nlohmann::json::array({ 1, 2, 7 }));

	const std::vector<TilePosition> positions { { .x = 1, .y = 2, .z = 7 }, { .x = 3, .y = 4, .z = 6 } };
	const nlohmann::json patch = TestServer::BuildMapPatchRequest("t0k", positions, "T1RCTQ==");
	CHECK(patch["type"] == "editor_map_patch");
	CHECK(patch["token"] == "t0k");
	CHECK(patch["positions"].size() == 2);
	CHECK(patch["positions"][1] == nlohmann::json::array({ 3, 4, 6 }));
	CHECK(patch["otbm"] == "T1RCTQ==");
}

TEST_CASE("server replies: counts, refusals and patch errors", "[test_server]") {
	const auto ok = TestServer::ParseServerReply(200, R"({"replaced": 3, "cleared": 1, "keptItems": 2})");
	CHECK(ok.ok);
	CHECK(ok.replaced == 3);
	CHECK(ok.cleared == 1);
	CHECK(ok.kept_items == 2);

	const auto refused = TestServer::ParseServerReply(200, R"({"errorCode": 11, "errorMessage": "Wrong editor token."})");
	CHECK_FALSE(refused.ok);
	CHECK_FALSE(refused.retry);
	CHECK(refused.error == "Wrong editor token.");

	const auto busy = TestServer::ParseServerReply(200, R"({"errorCode": 13, "errorMessage": "The game did not apply the patch in time."})");
	CHECK_FALSE(busy.ok);
	CHECK(busy.retry);

	const auto broken = TestServer::ParseServerReply(422, R"({"replaced": 1, "cleared": 0, "keptItems": 0, "error": "Invalid OTBM file format"})");
	CHECK_FALSE(broken.ok);
	CHECK_FALSE(broken.retry);
	CHECK(broken.replaced == 1);
	CHECK(broken.error == "Invalid OTBM file format");

	const auto silent = TestServer::ParseServerReply(0, "");
	CHECK_FALSE(silent.ok);
	CHECK(silent.retry);
	CHECK_FALSE(silent.error.empty());
}

TEST_CASE("a server reply with fields of another type is read without throwing", "[test_server]") {
	const auto odd = TestServer::ParseServerReply(200, R"({"replaced": -1, "cleared": "2", "keptItems": 1.5})");
	CHECK(odd.ok);
	CHECK(odd.replaced == 0);
	CHECK(odd.cleared == 0);
	CHECK(odd.kept_items == 0);

	const auto text_code = TestServer::ParseServerReply(200, R"({"errorCode": "13", "errorMessage": 7})");
	CHECK_FALSE(text_code.ok);
	CHECK_FALSE(text_code.retry);
	CHECK_FALSE(text_code.error.empty());

	const auto odd_error = TestServer::ParseServerReply(500, R"({"error": {"detail": "x"}})");
	CHECK_FALSE(odd_error.ok);
	CHECK_FALSE(odd_error.error.empty());
}
