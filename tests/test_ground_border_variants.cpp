// Ground border variants (<alternate_border>) on a real map: loading from XML and what the border
// calculator places with a picked variant, with evidence around the tile, and with neither.
// Linked into the test_magic_wand_plan full-editor binary (see CMakeLists.txt).
#include "app/main.h"
#include "brushes/brush.h"
#include "brushes/ground/border_variant_choice.h"
#include "brushes/ground/ground_border_calculator.h"
#include "brushes/ground/ground_brush.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "ext/pugixml.hpp"
#include "game/item.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"
#include "ui/ground_border_variant_picker.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

extern Brushes g_brushes;

namespace {

	constexpr ServerItemId kSand = 5100;
	constexpr ServerItemId kGrass = 5101;
	constexpr ServerItemId kMountain = 5102;
	constexpr ServerItemId kCliff = 5103;
	constexpr ServerItemId kCliffDefault = 5104;
	constexpr ServerItemId kDefaultBorder = 5201;
	constexpr ServerItemId kRockyBorder = 5202;
	constexpr ServerItemId kMountainEdge = 5203;
	constexpr ServerItemId kCliffEdge = 5204;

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

	struct VariantWorld {
		VariantWorld() {
			g_item_definitions.clear();
			g_brushes.clear();
			GroundBrush::init();
			Define(kSand, ITEM_GROUP_GROUND);
			Define(kGrass, ITEM_GROUP_GROUND);
			Define(kMountain, ITEM_GROUP_GROUND);
			Define(kCliff, ITEM_GROUP_GROUND);
			Define(kCliffDefault, ITEM_GROUP_GROUND);
			Define(kDefaultBorder, ITEM_GROUP_NONE);
			Define(kRockyBorder, ITEM_GROUP_NONE);
			Define(kMountainEdge, ITEM_GROUP_NONE);
			Define(kCliffEdge, ITEM_GROUP_NONE);

			std::vector<std::string> warnings;
			Load(BorderXml(1, kDefaultBorder), [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load(BorderXml(2, kRockyBorder), [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			// type="optional" marks the pieces as optional (mountain) border items, as in borders.xml.
			std::string mountain_edge = BorderXml(3, kMountainEdge);
			mountain_edge.insert(mountain_edge.find('>'), " type=\"optional\"");
			Load(mountain_edge, [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load(BorderXml(4, kCliffEdge), [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load("<brush z-order=\"0\"><item id=\"" + std::to_string(kSand) + "\" chance=\"1\"/></brush>", [&](pugi::xml_node node) {
				REQUIRE(sand.load(node, warnings));
			});
			Load("<brush z-order=\"1\"><item id=\"" + std::to_string(kGrass) + "\" chance=\"1\"/><border align=\"outer\" id=\"1\"/>"
				 "<alternate_border name=\"rocky\"><border align=\"outer\" id=\"2\"/></alternate_border>"
				 "<alternate_border name=\"rocky\"><border align=\"outer\" id=\"1\"/></alternate_border>"
				 "<alternate_border name=\"default\"/></brush>",
				 [&](pugi::xml_node node) { REQUIRE(grass.load(node, warnings)); });
			// Mountain: only an optional border (no outer "to none" block in any set).
			Load("<brush z-order=\"2\"><item id=\"" + std::to_string(kMountain) + "\" chance=\"1\"/><optional id=\"3\"/></brush>",
				 [&](pugi::xml_node node) { REQUIRE(mountain.load(node, warnings)); });
			// Cliff: an outer "to none" block only in a variant, which sets the brush-wide zilch flag.
			Load("<brush z-order=\"3\"><item id=\"" + std::to_string(kCliff) + "\" chance=\"1\"/>"
				 "<alternate_border name=\"edge\"><border align=\"outer\" to=\"none\" id=\"4\"/></alternate_border></brush>",
				 [&](pugi::xml_node node) { REQUIRE(cliff.load(node, warnings)); });
			// Cliff with the outer "to none" block in its default set.
			Load("<brush z-order=\"4\"><item id=\"" + std::to_string(kCliffDefault)
					 + "\" chance=\"1\"/><border align=\"outer\" to=\"none\" id=\"4\"/></brush>",
				 [&](pugi::xml_node node) { REQUIRE(cliff_default.load(node, warnings)); });
			load_warnings = warnings;
		}

		template <typename F>
		static void Load(const std::string& xml, F&& use) {
			pugi::xml_document doc;
			REQUIRE(doc.load_buffer(xml.data(), xml.size()));
			use(doc.first_child());
		}

		// Sand at (10,10) with grass to its east: the sand tile gets the grass outer border.
		Tile* Layout(Map& map) const {
			Tile* sand_tile = map.createTile(10, 10, 7);
			sand_tile->ground = std::make_unique<Item>(kSand, 0);
			Tile* grass_tile = map.createTile(11, 10, 7);
			grass_tile->ground = std::make_unique<Item>(kGrass, 0);
			return sand_tile;
		}

		static bool Has(const Tile* tile, ServerItemId id) {
			return std::ranges::any_of(tile->items, [id](const auto& item) { return item->getID() == id; });
		}

		GroundBrush sand;
		GroundBrush grass;
		GroundBrush mountain;
		GroundBrush cliff;
		GroundBrush cliff_default;
		std::vector<std::string> load_warnings;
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

TEST_CASE("alternate_border loads into its own set and rejects bad names", "[ground_border_variants]") {
	VariantWorld world;
	REQUIRE(world.grass.getBorderVariants().size() == 1);
	CHECK(world.grass.getBorderVariants()[0].name == "rocky");
	CHECK(world.grass.findBorderVariant("rocky") == size_t { 0 });
	CHECK_FALSE(world.grass.findBorderVariant("default").has_value());
	CHECK(world.grass.getBorders().size() == 1);
	CHECK(&world.grass.getBorderSet(std::nullopt) == &world.grass.getBorders());
	CHECK(&world.grass.getBorderSet(size_t { 5 }) == &world.grass.getBorders());
	// The variant's pieces belong to the brush too (magic wand, replace tool).
	CHECK(world.grass.ownsBorderItem(kRockyBorder));
	CHECK(world.grass.getBorderVariantIdSets().variant_ids.front() == std::vector<uint32_t> { kRockyBorder });
	// The duplicate name and the reserved "default" name were warned about.
	const auto warned = [&](const char* text) {
		return std::ranges::any_of(world.load_warnings, [text](const std::string& w) { return w.find(text) != std::string::npos; });
	};
	CHECK(warned("Duplicate ground alternate_border name 'rocky'"));
	CHECK(warned("name other than 'default'"));
}

TEST_CASE("borders use the picked variant, the variant around the tile, or the default", "[ground_border_variants]") {
	VariantWorld world;
	CopyBuffer copybuffer;
	MapVersion version;

	SECTION("no choice and no evidence: default set") {
		Editor editor(copybuffer, version);
		Tile* tile = world.Layout(editor.map);
		GroundBorderCalculator::calculate(&editor.map, tile);
		CHECK(VariantWorld::Has(tile, kDefaultBorder));
		CHECK_FALSE(VariantWorld::Has(tile, kRockyBorder));
	}

	SECTION("a picked variant for the painted brush") {
		Editor editor(copybuffer, version);
		Tile* tile = world.Layout(editor.map);
		const GroundBorderVariantSelection rocky { &world.grass, 0 };
		GroundBorderCalculator::calculate(&editor.map, tile, &rocky);
		CHECK(VariantWorld::Has(tile, kRockyBorder));
		CHECK_FALSE(VariantWorld::Has(tile, kDefaultBorder));
	}

	SECTION("a choice for another brush does not apply") {
		Editor editor(copybuffer, version);
		Tile* tile = world.Layout(editor.map);
		const GroundBorderVariantSelection other { &world.sand, 0 };
		GroundBorderCalculator::calculate(&editor.map, tile, &other);
		CHECK(VariantWorld::Has(tile, kDefaultBorder));
	}

	SECTION("recalculating keeps the variant the tile already shows") {
		Editor editor(copybuffer, version);
		Tile* tile = world.Layout(editor.map);
		const GroundBorderVariantSelection rocky { &world.grass, 0 };
		GroundBorderCalculator::calculate(&editor.map, tile, &rocky);
		REQUIRE(VariantWorld::Has(tile, kRockyBorder));
		GroundBorderCalculator::calculate(&editor.map, tile); // e.g. Borderize Selection
		CHECK(VariantWorld::Has(tile, kRockyBorder));
		CHECK_FALSE(VariantWorld::Has(tile, kDefaultBorder));
	}
}

TEST_CASE("mountains on an empty tile next to outer-zilch grounds", "[ground_border_variants]") {
	// An empty tile (no ground) at (10,10) that already shows a mountain piece, so it wants the
	// optional border. Neighbours are scanned north (10,9) before east (11,10).
	VariantWorld world;
	CopyBuffer copybuffer;
	MapVersion version;
	const auto border_empty = [](Map& map, std::optional<ServerItemId> north, ServerItemId east) {
		Tile* empty = map.createTile(10, 10, 7);
		empty->items.push_back(std::make_unique<Item>(kMountainEdge, 0));
		TileOperations::update(empty);
		REQUIRE(empty->hasOptionalBorder());
		if (north) {
			Tile* tile = map.createTile(10, 9, 7);
			tile->ground = std::make_unique<Item>(*north, 0);
		}
		Tile* tile = map.createTile(11, 10, 7);
		tile->ground = std::make_unique<Item>(east, 0);
		GroundBorderCalculator::calculate(&map, empty);
		return empty;
	};

	SECTION("a ground with only an optional border keeps its mountain on the empty tile") {
		// hasOuterZilchBorder counts the optional border, so the mountain path runs without a block.
		Editor editor(copybuffer, version);
		const Tile* empty = border_empty(editor.map, std::nullopt, kMountain);
		CHECK(VariantWorld::Has(empty, kMountainEdge));
	}

	SECTION("a neighbour whose set in use has no \"to none\" block does not cancel a later mountain") {
		// The cliff's "to none" block is only in a variant (brush-wide zilch flag, nothing resolved
		// with the default set): it must not clear the optional-border state before the mountain.
		Editor editor(copybuffer, version);
		const Tile* empty = border_empty(editor.map, kCliff, kMountain);
		CHECK(VariantWorld::Has(empty, kMountainEdge));
		CHECK_FALSE(VariantWorld::Has(empty, kCliffEdge));
	}

	SECTION("a resolved \"to none\" block without an optional border still clears it, as before") {
		Editor editor(copybuffer, version);
		const Tile* empty = border_empty(editor.map, kCliffDefault, kMountain);
		CHECK(VariantWorld::Has(empty, kCliffEdge));
		CHECK_FALSE(VariantWorld::Has(empty, kMountainEdge));
	}
}

TEST_CASE("the picker preview borders lower neighbours with the picked set", "[ground_border_variants]") {
	VariantWorld world;
	// A registered lower ground without borders: the preview puts it around the centre tile.
	constexpr ServerItemId kPlain = 5102;
	Define(kPlain, ITEM_GROUP_GROUND);
	std::vector<std::string> warnings;
	const std::string plain_xml = "<brush name=\"plain\" type=\"ground\" z-order=\"0\"><item id=\"" + std::to_string(kPlain)
		+ "\" chance=\"1\"/></brush>";
	VariantWorld::Load(plain_xml,
		[&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBrush(node, warnings)); });

	const auto has = [](const std::vector<uint16_t>& ids, ServerItemId id) { return std::ranges::find(ids, id) != ids.end(); };
	const GroundBorderVariantPreview::Tiles plain = GroundBorderVariantPreview::Build(world.grass, std::nullopt);
	const GroundBorderVariantPreview::Tiles rocky = GroundBorderVariantPreview::Build(world.grass, size_t { 0 });
	REQUIRE(plain.items.size() == 9);
	REQUIRE(rocky.items.size() == 9);
	REQUIRE_FALSE(plain.items[4].empty());
	CHECK(plain.items[4].front() == kGrass);
	for (const int index : { 1, 3, 5, 7 }) {
		CHECK(has(plain.items[index], kDefaultBorder));
		CHECK_FALSE(has(plain.items[index], kRockyBorder));
		CHECK(has(rocky.items[index], kRockyBorder));
		// The helper ground only drives the calculation; it is not drawn.
		CHECK_FALSE(has(rocky.items[index], kPlain));
	}
}
