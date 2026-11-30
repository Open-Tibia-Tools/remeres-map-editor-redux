// Ground border z-order modes on a real map: what the border calculator places between grass
// (low z-order) and sand (high z-order) with each mode and painted brush.
// Linked into the test_magic_wand_plan full-editor binary (see CMakeLists.txt).
#include "app/main.h"
#include "brushes/brush.h"
#include "brushes/ground/ground_border_calculator.h"
#include "brushes/ground/ground_border_z_order.h"
#include "brushes/ground/ground_brush.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "ext/pugixml.hpp"
#include "game/item.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

extern Brushes g_brushes;

namespace {

	constexpr ServerItemId kGrass = 5300;
	constexpr ServerItemId kSand = 5301;
	constexpr ServerItemId kOther = 5302;
	constexpr ServerItemId kInnerSand = 5303;
	constexpr ServerItemId kGrassBorder = 5401;
	constexpr ServerItemId kSandBorder = 5402;
	constexpr ServerItemId kInnerSandBorder = 5403;

	void Define(ServerItemId id, ItemGroup_t group) {
		ResolvedItemDefinitionRow row;
		row.server_id = id;
		row.client_id = static_cast<uint16_t>(id);
		row.group = group;
		g_item_definitions.append(std::move(row));
	}

	std::string BorderXml(int id, ServerItemId item) {
		std::string xml = "<border id=\"" + std::to_string(id) + "\">";
		for (const char* edge : { "n", "e", "s", "w", "cnw", "cne", "cse", "csw", "dnw", "dne", "dse", "dsw" }) {
			xml += "<borderitem edge=\"" + std::string(edge) + "\" item=\"" + std::to_string(item) + "\"/>";
		}
		return xml + "</border>";
	}

	template <typename F>
	void Load(const std::string& xml, F&& use) {
		pugi::xml_document doc;
		REQUIRE(doc.load_buffer(xml.data(), xml.size()));
		use(doc.first_child());
	}

	std::string GroundXml(int z_order, ServerItemId item, int border_id) {
		return "<brush z-order=\"" + std::to_string(z_order) + "\"><item id=\"" + std::to_string(item)
			+ "\" chance=\"1\"/><border align=\"outer\" id=\"" + std::to_string(border_id) + "\"/></brush>";
	}

	// Sand-like ground (z 9) with outer border 2 and an inner border 3 towards every ground.
	std::string InnerGroundXml(ServerItemId item) {
		return "<brush z-order=\"9\"><item id=\"" + std::to_string(item)
			+ "\" chance=\"1\"/><border align=\"outer\" id=\"2\"/><border align=\"inner\" id=\"3\"/></brush>";
	}

	// Grass (z 1, border 1) at (10,10) next to sand (z 9, border 2) at (11,10).
	struct ZOrderWorld {
		ZOrderWorld() {
			g_item_definitions.clear();
			g_brushes.clear();
			GroundBrush::init();
			Define(kGrass, ITEM_GROUP_GROUND);
			Define(kSand, ITEM_GROUP_GROUND);
			Define(kOther, ITEM_GROUP_GROUND);
			Define(kInnerSand, ITEM_GROUP_GROUND);
			Define(kGrassBorder, ITEM_GROUP_NONE);
			Define(kSandBorder, ITEM_GROUP_NONE);
			Define(kInnerSandBorder, ITEM_GROUP_NONE);
			std::vector<std::string> warnings;
			Load(BorderXml(1, kGrassBorder), [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load(BorderXml(2, kSandBorder), [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load(BorderXml(3, kInnerSandBorder), [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load(GroundXml(1, kGrass, 1), [&](pugi::xml_node node) { REQUIRE(grass.load(node, warnings)); });
			Load(GroundXml(9, kSand, 2), [&](pugi::xml_node node) { REQUIRE(sand.load(node, warnings)); });
			Load(GroundXml(5, kOther, 1), [&](pugi::xml_node node) { REQUIRE(other.load(node, warnings)); });
			Load(InnerGroundXml(kInnerSand), [&](pugi::xml_node node) { REQUIRE(inner_sand.load(node, warnings)); });
		}

		// Borders both tiles with `context` and returns {grass tile, tile of `right_ground`}.
		std::pair<Tile*, Tile*> Border(Map& map, const GroundBorderZOrderContext* context, ServerItemId right_ground = kSand) const {
			Tile* grass_tile = map.createTile(10, 10, 7);
			grass_tile->ground = std::make_unique<Item>(kGrass, 0);
			Tile* sand_tile = map.createTile(11, 10, 7);
			sand_tile->ground = std::make_unique<Item>(right_ground, 0);
			GroundBorderCalculator::calculate(&map, grass_tile, context);
			GroundBorderCalculator::calculate(&map, sand_tile, context);
			return { grass_tile, sand_tile };
		}

		static bool Has(const Tile* tile, ServerItemId id) {
			return std::ranges::any_of(tile->items, [id](const auto& item) { return item->getID() == id; });
		}

		GroundBrush grass;
		GroundBrush sand;
		GroundBrush other;
		GroundBrush inner_sand;
		// Declared after the brushes, so it runs first on destruction, also when a load assertion in
		// the constructor throws: the globals never keep pointers to destroyed brushes.
		struct GlobalsGuard {
			~GlobalsGuard() {
				g_item_definitions.clear();
				g_brushes.clear();
			}
		} globals_guard;
	};

} // namespace

TEST_CASE("z-order modes decide which ground borders which on a map", "[ground_border_z_order]") {
	ZOrderWorld world;
	CopyBuffer copybuffer;
	MapVersion version;

	SECTION("no context: the higher sand borders onto the grass tile") {
		Editor editor(copybuffer, version);
		const auto [grass_tile, sand_tile] = world.Border(editor.map, nullptr);
		CHECK(ZOrderWorld::Has(grass_tile, kSandBorder));
		CHECK_FALSE(ZOrderWorld::Has(sand_tile, kGrassBorder));
	}

	SECTION("off: same as no context") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext off { &world.grass, GroundBorderZOrder::Off };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &off);
		CHECK(ZOrderWorld::Has(grass_tile, kSandBorder));
		CHECK_FALSE(ZOrderWorld::Has(sand_tile, kGrassBorder));
	}

	SECTION("higher while painting grass: grass borders onto the sand") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext higher { &world.grass, GroundBorderZOrder::Higher };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &higher);
		CHECK_FALSE(ZOrderWorld::Has(grass_tile, kSandBorder));
		CHECK(ZOrderWorld::Has(sand_tile, kGrassBorder));
	}

	SECTION("border only while painting grass: only the grass tile takes the sand border") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext border_only { &world.grass, GroundBorderZOrder::BorderOnly };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &border_only);
		CHECK(ZOrderWorld::Has(grass_tile, kSandBorder));
		CHECK_FALSE(ZOrderWorld::Has(sand_tile, kGrassBorder));
	}

	SECTION("border only while painting sand: the sand tile takes the grass border, unlike off") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext border_only { &world.sand, GroundBorderZOrder::BorderOnly };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &border_only);
		// Off would put the sand border on the grass tile and nothing on the sand tile.
		CHECK(ZOrderWorld::Has(sand_tile, kGrassBorder));
		CHECK_FALSE(ZOrderWorld::Has(grass_tile, kSandBorder));
	}

	SECTION("lower on a ground with an inner border: the painted tile takes the neighbour's outer border") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext lower { &world.inner_sand, GroundBorderZOrder::Lower };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &lower, kInnerSand);
		CHECK(ZOrderWorld::Has(sand_tile, kGrassBorder));
		CHECK_FALSE(ZOrderWorld::Has(sand_tile, kInnerSandBorder)); // the regular path picked this one
		CHECK_FALSE(ZOrderWorld::Has(grass_tile, kSandBorder));
	}

	SECTION("lower while painting sand: the grass borders onto the sand") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext lower { &world.sand, GroundBorderZOrder::Lower };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &lower);
		CHECK_FALSE(ZOrderWorld::Has(grass_tile, kSandBorder));
		CHECK(ZOrderWorld::Has(sand_tile, kGrassBorder));
	}

	SECTION("a mode for another brush leaves this pair to the brush data") {
		Editor editor(copybuffer, version);
		const GroundBorderZOrderContext elsewhere { &world.other, GroundBorderZOrder::Higher };
		const auto [grass_tile, sand_tile] = world.Border(editor.map, &elsewhere);
		CHECK(ZOrderWorld::Has(grass_tile, kSandBorder));
		CHECK_FALSE(ZOrderWorld::Has(sand_tile, kGrassBorder));
	}
}
