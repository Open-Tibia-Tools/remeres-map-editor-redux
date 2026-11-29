#include "app/application.h"
#include "app/definitions.h"
#include "app/main.h"
#include "game/item.h"
#include "item_definitions/core/item_definition_fragments.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"
#include "test_server/tile_patch_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

// These two symbols live in application.cpp, which is intentionally excluded
// from the test link so its main() does not conflict with the test entry point.
Application& wxGetApp() {
	static Application* application = nullptr;
	return *application;
}

void Application::Unload() {
}

namespace {

	constexpr ServerItemId kGround = 4526;
	constexpr ServerItemId kThing = 2160;

	// Items are created from injected definitions, so no client version is loaded.
	struct Definitions {
		Definitions() {
			g_item_definitions.clear();
			Define(kGround, "grass", ITEM_GROUP_GROUND);
			Define(kThing, "thing", ITEM_GROUP_NONE);
		}
		~Definitions() {
			g_item_definitions.clear();
		}

		static void Define(ServerItemId id, std::string name, ItemGroup_t group) {
			ResolvedItemDefinitionRow row;
			row.server_id = id;
			row.client_id = id;
			row.group = group;
			row.type = ITEM_TYPE_NONE;
			row.name = std::move(name);
			g_item_definitions.append(std::move(row));
		}
	};

	// The OTB node tree the server's loader sees: escapes removed, props split
	// from children.
	struct Node {
		uint8_t type = 0;
		std::string props;
		std::vector<Node> children;
	};

	Node ParseNode(const std::string& data, size_t& at) {
		REQUIRE(static_cast<uint8_t>(data.at(at)) == 0xFE);
		Node node;
		node.type = static_cast<uint8_t>(data.at(at + 1));
		at += 2;
		while (at < data.size()) {
			const auto byte = static_cast<uint8_t>(data[at]);
			if (byte == 0xFE) {
				node.children.push_back(ParseNode(data, at));
			} else if (byte == 0xFF) {
				++at;
				return node;
			} else if (byte == 0xFD) {
				node.props.push_back(data.at(at + 1));
				at += 2;
			} else {
				node.props.push_back(data[at]);
				++at;
			}
		}
		FAIL("unterminated node");
		return node;
	}

	uint16_t U16(const std::string& props, size_t at) {
		return static_cast<uint16_t>(static_cast<uint8_t>(props.at(at)) | (static_cast<uint8_t>(props.at(at + 1)) << 8));
	}

} // namespace

TEST_CASE("a tile patch is an OTBM tree with the changed tiles that still exist", "[test_server][patch]") {
	Definitions definitions;
	Map map;

	Tile* tile = map.createTile(1000, 1001, 7);
	tile->addItem(std::make_unique<Item>(kGround, 0));
	tile->addItem(std::make_unique<Item>(kThing, 0));

	const std::vector<TestServer::TilePosition> positions {
		{ .x = 1000, .y = 1001, .z = 7 },
		{ .x = 1002, .y = 1001, .z = 7 }, // no tile: the server clears it
	};

	const auto patches = TestServer::WriteTilePatches(map, positions);
	REQUIRE(patches.size() == 1);
	CHECK(patches[0].positions == positions);

	const std::string& otbm = patches[0].otbm;
	REQUIRE(otbm.substr(0, 4) == "OTBM");

	size_t at = 4;
	const Node root = ParseNode(otbm, at);
	CHECK(at == otbm.size());
	CHECK(root.type == 0);
	REQUIRE(root.props.size() == 16); // version, width, height, items major, items minor

	REQUIRE(root.children.size() == 1);
	const Node& map_data = root.children[0];
	CHECK(map_data.type == 2); // OTBM_MAP_DATA

	REQUIRE(map_data.children.size() == 1);
	const Node& area = map_data.children[0];
	CHECK(area.type == 4); // OTBM_TILE_AREA
	REQUIRE(area.props.size() == 5);
	CHECK(U16(area.props, 0) == (1000 & 0xFF00));
	CHECK(U16(area.props, 2) == (1001 & 0xFF00));
	CHECK(static_cast<uint8_t>(area.props[4]) == 7);

	REQUIRE(area.children.size() == 1);
	const Node& tile_node = area.children[0];
	CHECK(tile_node.type == 5); // OTBM_TILE
	REQUIRE(tile_node.props.size() >= 5);
	CHECK(static_cast<uint8_t>(tile_node.props[0]) == (1000 & 0xFF));
	CHECK(static_cast<uint8_t>(tile_node.props[1]) == (1001 & 0xFF));
	// The ground is written inline, the other item as a child node.
	CHECK(static_cast<uint8_t>(tile_node.props[2]) == 9); // OTBM_ATTR_ITEM
	CHECK(U16(tile_node.props, 3) == kGround);
	REQUIRE(tile_node.children.size() == 1);
	CHECK(tile_node.children[0].type == 6); // OTBM_ITEM
	CHECK(U16(tile_node.children[0].props, 0) == kThing);

	// Diagnostics for a check against a running server: RME_TEST_PATCH_OUT=<file>.
	if (const char* out = std::getenv("RME_TEST_PATCH_OUT")) {
		std::ofstream(out, std::ios::binary) << otbm;
	}
}

TEST_CASE("large changes are split under the server's request limit", "[test_server][patch]") {
	Definitions definitions;
	Map map;

	std::vector<TestServer::TilePosition> positions;
	for (int32_t x = 0; x < 150; ++x) {
		for (int32_t y = 0; y < 100; ++y) {
			positions.push_back({ .x = 2000 + x, .y = 2000 + y, .z = 7 });
		}
	}

	const auto patches = TestServer::WriteTilePatches(map, positions);
	REQUIRE(patches.size() == 2);
	CHECK(patches[0].positions.size() + patches[1].positions.size() == positions.size());
	for (const auto& patch : patches) {
		CHECK(patch.otbm.substr(0, 4) == "OTBM");
		size_t at = 4;
		const Node root = ParseNode(patch.otbm, at);
		CHECK(at == patch.otbm.size());
		REQUIRE(root.children.size() == 1);
		CHECK(root.children[0].children.empty()); // no tiles: every position is cleared
	}
}
