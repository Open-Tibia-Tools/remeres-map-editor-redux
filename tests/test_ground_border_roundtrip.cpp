#include "app/application.h"
#include "app/definitions.h"
#include "app/main.h"
#include "app/settings.h"
#include "brushes/brush.h"
#include "brushes/ground/auto_border.h"
#include "brushes/ground/ground_border_calculator.h"
#include "brushes/ground/ground_brush.h"
#include "ext/pugixml.hpp"
#include "game/item.h"
#include "game/materials.h"
#include "io/iomap_otbm.h"
#include "item_definitions/core/item_definition_fragments.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_store_builder.h"
#include "item_definitions/core/item_definition_types.h"
#include "item_definitions/formats/otb/otb_item_parser.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

Application& wxGetApp() {
	static Application* application = nullptr;
	return *application;
}

void Application::Unload() { }

namespace {

	constexpr int kFloor = 7;

	struct ScopedEditorEnv {
		ScopedEditorEnv() {
			g_settings.setDefaults();
			g_item_definitions.clear();
			g_brushes.clear();
			g_materials.clear();
		}
		~ScopedEditorEnv() {
			g_materials.clear();
			g_brushes.clear();
			g_item_definitions.clear();
		}
	};

	void defineItem(
		ServerItemId id,
		std::string name,
		ItemGroup_t group,
		uint64_t flags = 0,
		int top_order = 0
	) {
		ResolvedItemDefinitionRow row;
		row.server_id = id;
		row.client_id = id;
		row.group = group;
		row.type = ITEM_TYPE_NONE;
		row.flags = flags;
		row.always_on_top_order = top_order;
		row.name = std::move(name);
		g_item_definitions.append(std::move(row));
	}

	void defineBorderItems(uint16_t start_id, uint16_t count, ItemGroup_t group, std::string_view name) {
		for (uint16_t i = 0; i < count; ++i) {
			defineItem(static_cast<uint16_t>(start_id + i), std::string(name), group);
		}
	}

	void loadXmlBorder(std::string_view xml, std::vector<std::string>& warnings) {
		pugi::xml_document doc;
		REQUIRE(doc.load_buffer(xml.data(), xml.size()));
		REQUIRE(g_brushes.unserializeBorder(doc.document_element(), warnings));
	}

	GroundBrush* loadXmlGroundBrush(std::string_view xml, std::vector<std::string>& warnings) {
		pugi::xml_document doc;
		REQUIRE(doc.load_buffer(xml.data(), xml.size()));
		REQUIRE(g_brushes.unserializeBrush(doc.document_element(), warnings));
		const std::string name = doc.document_element().attribute("name").as_string();
		Brush* brush = g_brushes.getBrush(name);
		REQUIRE(brush != nullptr);
		auto* gb = brush->as<GroundBrush>();
		REQUIRE(gb != nullptr);
		return gb;
	}

	void paintGroundBox(Map& map, GroundBrush* brush, int x0, int y0, int x1, int y1, int z = kFloor) {
		for (int x = x0; x <= x1; ++x) {
			for (int y = y0; y <= y1; ++y) {
				Tile* tile = map.getOrCreateTile(Position(x, y, z));
				TileOperations::cleanBorders(tile);
				brush->draw(&map, tile, nullptr);
			}
		}
		for (int x = x0 - 1; x <= x1 + 1; ++x) {
			for (int y = y0 - 1; y <= y1 + 1; ++y) {
				TileLocation* loc = map.createTileL(x, y, z);
				Tile* tile = loc->get();
				if (!tile) {
					auto new_tile = map.allocator(loc);
					GroundBorderCalculator::calculate(&map, new_tile.get());
					if (!new_tile->empty()) {
						static_cast<void>(map.setTile(Position(x, y, z), std::move(new_tile)));
					}
				} else {
					GroundBorderCalculator::calculate(&map, tile);
				}
			}
		}
	}

	void removeOtbmWithCompanions(const std::filesystem::path& path) {
		std::filesystem::remove(path);
		const std::filesystem::path dir = path.parent_path();
		const std::string stem = path.stem().string();
		std::filesystem::remove(dir / (stem + "-spawn.xml"));
		std::filesystem::remove(dir / (stem + "-house.xml"));
		std::filesystem::remove(dir / (stem + "-waypoint.xml"));
	}

	void saveAndReloadMap(Map& src, Map& dst, const std::filesystem::path& path) {
		removeOtbmWithCompanions(path);
		{
			IOMapOTBM writer(src.getVersion());
			REQUIRE(writer.saveMap(src, FileName(wxString(path.wstring()))));
		}
		{
			IOMapOTBM reader(src.getVersion());
			REQUIRE(reader.loadMap(dst, FileName(wxString(path.wstring()))));
		}
		removeOtbmWithCompanions(path);
	}

	bool tileHasItemId(const Tile* tile, uint16_t id) {
		if (!tile) {
			return false;
		}
		return std::ranges::any_of(tile->items, [id](const auto& item) {
			return item && item->getID() == id;
		});
	}

	constexpr std::string_view kBorder1Xml = R"xml(
		<border id="1">
			<borderitem edge="n" item="357" />
			<borderitem edge="s" item="356" />
			<borderitem edge="e" item="358" />
			<borderitem edge="w" item="359" />
			<borderitem edge="cse" item="360" />
			<borderitem edge="csw" item="361" />
			<borderitem edge="cne" item="363" />
			<borderitem edge="cnw" item="362" />
			<borderitem edge="dsw" item="365" />
			<borderitem edge="dse" item="364" />
			<borderitem edge="dne" item="367" />
			<borderitem edge="dnw" item="366" />
		</border>
	)xml";

	constexpr std::string_view kOptionalBorder2Xml = R"xml(
		<border id="2">
			<borderitem edge="s" item="372" />
			<borderitem edge="n" item="371" />
			<borderitem edge="w" item="373" />
			<borderitem edge="e" item="374" />
			<borderitem edge="dnw" item="375" />
			<borderitem edge="dne" item="376" />
			<borderitem edge="dsw" item="378" />
			<borderitem edge="dse" item="377" />
			<borderitem edge="cne" item="380" />
			<borderitem edge="cnw" item="379" />
			<borderitem edge="csw" item="382" />
			<borderitem edge="cse" item="381" />
		</border>
	)xml";

	constexpr std::string_view kEarth760BrushXml = R"xml(
		<brush name="earth" type="ground" lookid="101" z-order="9500" solo_optional="true">
			<item id="101" chance="1" />
			<border super="true" id="1" align="inner" ground_equivalent="101" />
			<border super="true" id="1" align="inner" to="none" ground_equivalent="101" />
			<optional id="2" />
		</brush>
	)xml";

} // namespace

TEST_CASE("Case 1: 7.60 earth brush (id + ground_equivalent and optional border) preserves ground and reconnects after reload", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(101, "earth", ITEM_GROUP_GROUND, flagMask(ItemFlag::Unpassable) | flagMask(ItemFlag::FullTile));
	defineBorderItems(356, 12, ITEM_GROUP_GROUND, "dirt wall");
	defineBorderItems(371, 12, ITEM_GROUP_GROUND, "dirt wall");

	std::vector<std::string> warnings;
	loadXmlBorder(kBorder1Xml, warnings);
	loadXmlBorder(kOptionalBorder2Xml, warnings);
	GroundBrush* earth = loadXmlGroundBrush(kEarth760BrushXml, warnings);
	g_brushes.init();

	REQUIRE(warnings.empty());
	for (uint16_t id = 356; id <= 367; ++id) {
		const auto def = g_item_definitions.get(id);
		CHECK(def.isGroundTile());
		CHECK(def.hasFlag(ItemFlag::IsBorder));
		CHECK(def.attribute(ItemAttributeKey::BorderBaseGroundId) == 101);
		CHECK(def.editorData().brush == earth);
	}
	for (uint16_t id = 371; id <= 382; ++id) {
		const auto def = g_item_definitions.get(id);
		CHECK(def.isGroundTile());
		CHECK(def.hasFlag(ItemFlag::IsBorder));
		CHECK(def.attribute(ItemAttributeKey::BorderBaseGroundId) == 0);
	}

	Map map;
	map.convert(MapVersion { MAP_OTBM_1, CLIENT_VERSION_760 }, false);
	paintGroundBox(map, earth, 100, 100, 102, 102);

	// Also mark an optional border on a void tile adjacent to earth (101, 99) and on an earth edge (101, 100).
	Tile* void_opt = map.getOrCreateTile(Position(103, 101, kFloor));
	void_opt->setOptionalBorder(true);
	GroundBorderCalculator::calculate(&map, void_opt);
	REQUIRE(void_opt->ground == nullptr);
	REQUIRE_FALSE(void_opt->items.empty());

	const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "test_760_earth_roundtrip.otbm";
	Map reloaded;
	saveAndReloadMap(map, reloaded, tmp);

	// Center keeps 101, while straight edge and corner tiles store border variants directly in ground (items empty).
	const Tile* center = reloaded.getTile(101, 101, kFloor);
	const Tile* north = reloaded.getTile(101, 100, kFloor);
	const Tile* nw = reloaded.getTile(100, 100, kFloor);
	const Tile* se = reloaded.getTile(102, 102, kFloor);
	const Tile* void_opt_reloaded = reloaded.getTile(103, 101, kFloor);

	REQUIRE(center != nullptr);
	REQUIRE(center->ground != nullptr);
	CHECK(center->ground->getID() == 101);
	CHECK(center->items.empty());

	REQUIRE(north != nullptr);
	REQUIRE(north->ground != nullptr);
	CHECK(north->ground->getID() == 357);
	CHECK(north->getGroundBrush() == earth);
	CHECK(north->items.empty());

	REQUIRE(nw != nullptr);
	REQUIRE(nw->ground != nullptr);
	CHECK(nw->ground->getID() == 366);
	CHECK(nw->getGroundBrush() == earth);
	CHECK(nw->items.empty());

	REQUIRE(se != nullptr);
	REQUIRE(se->ground != nullptr);
	CHECK(se->ground->getID() == 364);
	CHECK(se->getGroundBrush() == earth);
	CHECK(se->items.empty());

	REQUIRE(void_opt_reloaded != nullptr);
	CHECK(void_opt_reloaded->ground == nullptr);
	CHECK(tileHasItemId(void_opt_reloaded, 373));

	// Paint new earth adjacent to the reloaded north edge and verify seamless reconnection.
	paintGroundBox(reloaded, earth, 100, 99, 102, 99);
	const Tile* new_north = reloaded.getTile(101, 99, kFloor);
	const Tile* old_north = reloaded.getTile(101, 100, kFloor);
	REQUIRE(new_north != nullptr);
	REQUIRE(old_north != nullptr);
	CHECK(new_north->ground->getID() == 357);
	CHECK(new_north->items.empty());
	CHECK(old_north->ground->getID() == 101);
	CHECK(old_north->items.empty());
}

TEST_CASE("Case 2: Legacy 7.60 OTBM (357 ground, 357 sole child, and duplicate 101+367) normalizes to single ground and reconnects", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(101, "earth", ITEM_GROUP_GROUND, flagMask(ItemFlag::Unpassable) | flagMask(ItemFlag::FullTile));
	defineBorderItems(356, 12, ITEM_GROUP_GROUND, "dirt wall");
	defineBorderItems(371, 12, ITEM_GROUP_GROUND, "dirt wall");

	std::vector<std::string> warnings;
	loadXmlBorder(kBorder1Xml, warnings);
	loadXmlBorder(kOptionalBorder2Xml, warnings);
	GroundBrush* earth = loadXmlGroundBrush(kEarth760BrushXml, warnings);
	g_brushes.init();

	Map legacy;
	legacy.convert(MapVersion { MAP_OTBM_1, CLIENT_VERSION_760 }, false);
	// South row (100..103, 101) is solid earth; (101, 100) has OTBM_ATTR_ITEM=357,
	// (102, 100) has sole child OTBM_ITEM=357, (103, 100) has duplicate (101 + 367),
	// and (105, 100) has complex ground 101 (AID=1234) + child 357.
	for (int x = 100; x <= 103; ++x) {
		legacy.getOrCreateTile(Position(x, 101, kFloor))->setGroundFast(Item::Create(101));
	}
	legacy.getOrCreateTile(Position(101, 100, kFloor))->setGroundFast(Item::Create(357));
	legacy.getOrCreateTile(Position(102, 100, kFloor))->addChildItemFast(Item::Create(357));
	Tile* dup = legacy.getOrCreateTile(Position(103, 100, kFloor));
	dup->setGroundFast(Item::Create(101));
	dup->addChildItemFast(Item::Create(367));
	// (104, 100): multiple stacked equivalent-border children in legacy OTBM [357, 358, 359] heal to single ground 359
	Tile* multi_dup = legacy.getOrCreateTile(Position(104, 100, kFloor));
	multi_dup->addChildItemFast(Item::Create(357));
	multi_dup->addChildItemFast(Item::Create(358));
	multi_dup->addChildItemFast(Item::Create(359));
	Tile* complex_dup = legacy.getOrCreateTile(Position(105, 100, kFloor));
	auto complex_ground = Item::Create(101);
	complex_ground->setActionID(1234);
	complex_dup->setGroundFast(std::move(complex_ground));
	complex_dup->addChildItemFast(Item::Create(357));

	const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "test_760_legacy_earth.otbm";
	Map reloaded;
	saveAndReloadMap(legacy, reloaded, tmp);

	for (const auto& [x, expected_id] : { std::pair { 101, uint16_t(357) }, std::pair { 102, uint16_t(357) }, std::pair { 103, uint16_t(367) }, std::pair { 104, uint16_t(359) } }) {
		const Tile* edge = reloaded.getTile(x, 100, kFloor);
		REQUIRE(edge != nullptr);
		REQUIRE(edge->ground != nullptr);
		CHECK(edge->ground->getID() == expected_id);
		CHECK(edge->getGroundBrush() == earth);
		CHECK(edge->items.empty());
	}

	const Tile* preserved_complex = reloaded.getTile(105, 100, kFloor);
	REQUIRE(preserved_complex != nullptr);
	REQUIRE(preserved_complex->ground != nullptr);
	CHECK(preserved_complex->ground->getID() == 101);
	CHECK(preserved_complex->ground->getActionID() == 1234);
	CHECK(tileHasItemId(preserved_complex, 357));

	paintGroundBox(reloaded, earth, 100, 99, 103, 99);
	const Tile* merged = reloaded.getTile(101, 100, kFloor);
	REQUIRE(merged != nullptr);
	CHECK(merged->ground->getID() == 359); // Only West (100, 100) is void
	CHECK(merged->items.empty());
	const Tile* merged_mid = reloaded.getTile(102, 100, kFloor);
	REQUIRE(merged_mid != nullptr);
	CHECK(merged_mid->ground->getID() == 101); // All 8 neighbours are earth -> reverts from 357 to 101
	CHECK(merged_mid->items.empty());
}

TEST_CASE("Case 3: Inline ground_equivalent (sandstone & sand-to-sea) plus specific overlay (4661) survive save/reload", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(231, "sand", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineItem(4608, "water", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(4632, 12, ITEM_GROUP_GROUND, "water border");
	defineItem(4526, "grass", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(4542, 12, ITEM_GROUP_NONE, "grass border");
	defineItem(4661, "shallow water", ITEM_GROUP_NONE, flagMask(ItemFlag::AlwaysOnBottom) | flagMask(ItemFlag::IsBorder));
	defineItem(777, "sandstone", ITEM_GROUP_GROUND, flagMask(ItemFlag::Unpassable) | flagMask(ItemFlag::FullTile));
	defineBorderItems(778, 12, ITEM_GROUP_GROUND, "sandstone wall");

	std::vector<std::string> warnings;
	loadXmlBorder(R"xml(
		<border id="38">
			<borderitem edge="n" item="4542" />
			<borderitem edge="s" item="4543" />
			<borderitem edge="e" item="4544" />
			<borderitem edge="w" item="4545" />
			<borderitem edge="cnw" item="4546" />
			<borderitem edge="cne" item="4547" />
			<borderitem edge="csw" item="4548" />
			<borderitem edge="cse" item="4549" />
			<borderitem edge="dnw" item="4550" />
			<borderitem edge="dne" item="4551" />
			<borderitem edge="dsw" item="4552" />
			<borderitem edge="dse" item="4553" />
		</border>
	)xml", warnings);
	GroundBrush* grass = loadXmlGroundBrush(R"xml(
		<brush name="grass" type="ground" lookid="4526" z-order="3500">
			<item id="4526" chance="1" />
			<border align="outer" id="38" />
		</brush>
	)xml", warnings);
	GroundBrush* sea = loadXmlGroundBrush(R"xml(
		<brush name="sea" type="ground" lookid="4608" z-order="6000">
			<item id="4608" chance="1" />
		</brush>
	)xml", warnings);
	loadXmlBorder(R"xml(
		<border id="41">
			<borderitem edge="n" item="4632" />
			<borderitem edge="e" item="4635" />
			<borderitem edge="s" item="4634" />
			<borderitem edge="w" item="4633" />
			<borderitem edge="cnw" item="4643" />
			<borderitem edge="cne" item="4642" />
			<borderitem edge="csw" item="4641" />
			<borderitem edge="cse" item="4640" />
			<borderitem edge="dnw" item="4639" />
			<borderitem edge="dne" item="4638" />
			<borderitem edge="dsw" item="4637" />
			<borderitem edge="dse" item="4636" />
		</border>
	)xml", warnings);
	GroundBrush* sand = loadXmlGroundBrush(R"xml(
		<brush name="sand" type="ground" lookid="231" z-order="3000">
			<item id="231" chance="1" />
			<border align="inner" to="sea" id="41" ground_equivalent="231">
				<specific keep_border="true">
					<conditions>
						<match_border id="41" edge="s" />
						<match_border id="38" edge="e" />
					</conditions>
					<actions>
						<replace_border id="41" edge="s" with="4661" />
					</actions>
				</specific>
			</border>
		</brush>
	)xml", warnings);
	GroundBrush* sandstone = loadXmlGroundBrush(R"xml(
		<brush name="sandstone" type="ground" lookid="777" z-order="8600">
			<item id="777" chance="1" />
			<border super="true" align="inner" ground_equivalent="777">
				<borderitem edge="n" item="778" />
				<borderitem edge="e" item="781" />
				<borderitem edge="s" item="779" />
				<borderitem edge="w" item="780" />
				<borderitem edge="cnw" item="786" />
				<borderitem edge="cne" item="787" />
				<borderitem edge="csw" item="789" />
				<borderitem edge="cse" item="788" />
				<borderitem edge="dnw" item="782" />
				<borderitem edge="dne" item="783" />
				<borderitem edge="dsw" item="785" />
				<borderitem edge="dse" item="784" />
			</border>
			<border super="true" align="inner" to="none" ground_equivalent="777">
				<borderitem edge="n" item="778" />
				<borderitem edge="e" item="781" />
				<borderitem edge="s" item="779" />
				<borderitem edge="w" item="780" />
				<borderitem edge="cnw" item="786" />
				<borderitem edge="cne" item="787" />
				<borderitem edge="csw" item="789" />
				<borderitem edge="cse" item="788" />
				<borderitem edge="dnw" item="782" />
				<borderitem edge="dne" item="783" />
				<borderitem edge="dsw" item="785" />
				<borderitem edge="dse" item="784" />
			</border>
		</brush>
	)xml", warnings);
	g_brushes.init();
	REQUIRE(warnings.empty());

	Map map;
	map.convert(MapVersion { MAP_OTBM_2, CLIENT_VERSION_860 }, false);
	// Paint sea around a 1-tile-wide sand peninsula so (101, 100) collapses N/E/W opaque ground borders cleanly.
	paintGroundBox(map, sea, 98, 98, 104, 104);
	paintGroundBox(map, sand, 101, 100, 101, 102);

	// Paint sand (101, 120) with sea to S (101, 121) and grass to E (102, 120) -> <specific> adds 4661 overlay over 4634 ground.
	paintGroundBox(map, sand, 100, 119, 101, 120);
	paintGroundBox(map, sea, 100, 121, 101, 121);
	paintGroundBox(map, grass, 102, 119, 102, 120);

	// Paint a 1-tile-wide sandstone strip over void at (120, 100..102).
	paintGroundBox(map, sandstone, 120, 100, 120, 102);

	const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "test_ge_inline_roundtrip.otbm";
	Map reloaded;
	saveAndReloadMap(map, reloaded, tmp);

	const Tile* sand_tip = reloaded.getTile(101, 100, kFloor);
	REQUIRE(sand_tip != nullptr);
	REQUIRE(sand_tip->ground != nullptr);
	CHECK(sand_tip->ground->getID() == 4633);
	CHECK(sand_tip->items.empty());

	const Tile* sand_specific = reloaded.getTile(101, 120, kFloor);
	REQUIRE(sand_specific != nullptr);
	REQUIRE(sand_specific->ground != nullptr);
	CHECK(sand_specific->ground->getID() == 231); // 4634 restored to base sand 231 beneath overlay 4661
	CHECK(sand_specific->getGroundBrush() == sand);
	CHECK(tileHasItemId(sand_specific, 4661));
	CHECK(tileHasItemId(sand_specific, 4544));
	CHECK(std::ranges::count_if(sand_specific->items, [](const auto& item) { return item && item->getID() == 4661; }) == 1);

	const Tile* stone_tip = reloaded.getTile(120, 100, kFloor);
	REQUIRE(stone_tip != nullptr);
	REQUIRE(stone_tip->ground != nullptr);
	CHECK(stone_tip->ground->getID() == 780);
	CHECK(stone_tip->items.empty());

	// Extend sand north into (101, 99) -> (101, 100) still has E+W sea -> 4633;
	// paint (100..102, 100) as sand -> (101, 100) becomes base 231 when interior!
	paintGroundBox(reloaded, sand, 100, 99, 102, 101);
	CHECK(reloaded.getTile(101, 100, kFloor)->ground->getID() == 231);
	CHECK(reloaded.getTile(101, 100, kFloor)->items.empty());

	paintGroundBox(reloaded, sandstone, 119, 99, 121, 101);
	CHECK(reloaded.getTile(120, 100, kFloor)->ground->getID() == 777);
	CHECK(reloaded.getTile(120, 100, kFloor)->items.empty());
}

TEST_CASE("Specific match_group on ground and delete_borders on void tile refresh tile state", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(231, "sand", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineItem(4608, "water", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(4632, 12, ITEM_GROUP_GROUND, "water border");
	defineItem(4526, "grass", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(4542, 12, ITEM_GROUP_NONE, "grass border");
	defineItem(4661, "shallow water", ITEM_GROUP_NONE, flagMask(ItemFlag::AlwaysOnBottom) | flagMask(ItemFlag::IsBorder));

	defineItem(5100, "cliff", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineItem(5150, "walkable pebble", ITEM_GROUP_NONE);
	defineBorderItems(5110, 12, ITEM_GROUP_NONE, "cliff outer border a");
	defineBorderItems(5130, 12, ITEM_GROUP_NONE, "cliff outer border b");
	g_item_definitions.setFlag(5112, ItemFlag::Unpassable, true);
	g_item_definitions.setFlag(5112, ItemFlag::IsOptionalBorder, true);

	std::vector<std::string> warnings;
	loadXmlBorder(R"xml(
		<border id="38">
			<borderitem edge="n" item="4542" />
			<borderitem edge="s" item="4543" />
			<borderitem edge="e" item="4544" />
			<borderitem edge="w" item="4545" />
			<borderitem edge="cnw" item="4546" />
			<borderitem edge="cne" item="4547" />
			<borderitem edge="csw" item="4548" />
			<borderitem edge="cse" item="4549" />
			<borderitem edge="dnw" item="4550" />
			<borderitem edge="dne" item="4551" />
			<borderitem edge="dsw" item="4552" />
			<borderitem edge="dse" item="4553" />
		</border>
	)xml", warnings);
	loadXmlBorder(R"xml(
		<border id="41" group="7">
			<borderitem edge="n" item="4632" />
			<borderitem edge="e" item="4635" />
			<borderitem edge="s" item="4634" />
			<borderitem edge="w" item="4633" />
			<borderitem edge="cnw" item="4643" />
			<borderitem edge="cne" item="4642" />
			<borderitem edge="csw" item="4641" />
			<borderitem edge="cse" item="4640" />
			<borderitem edge="dnw" item="4639" />
			<borderitem edge="dne" item="4638" />
			<borderitem edge="dsw" item="4637" />
			<borderitem edge="dse" item="4636" />
		</border>
	)xml", warnings);
	loadXmlBorder(R"xml(
		<border id="90">
			<borderitem edge="n" item="5110" />
			<borderitem edge="e" item="5111" />
			<borderitem edge="s" item="5112" />
			<borderitem edge="w" item="5113" />
			<borderitem edge="cnw" item="5114" />
			<borderitem edge="cne" item="5115" />
			<borderitem edge="csw" item="5116" />
			<borderitem edge="cse" item="5117" />
			<borderitem edge="dnw" item="5118" />
			<borderitem edge="dne" item="5119" />
			<borderitem edge="dsw" item="5120" />
			<borderitem edge="dse" item="5121" />
		</border>
	)xml", warnings);
	loadXmlBorder(R"xml(
		<border id="91">
			<borderitem edge="n" item="5130" />
			<borderitem edge="e" item="5131" />
			<borderitem edge="s" item="5132" />
			<borderitem edge="w" item="5133" />
			<borderitem edge="cnw" item="5134" />
			<borderitem edge="cne" item="5135" />
			<borderitem edge="csw" item="5136" />
			<borderitem edge="cse" item="5137" />
			<borderitem edge="dnw" item="5138" />
			<borderitem edge="dne" item="5139" />
			<borderitem edge="dsw" item="5140" />
			<borderitem edge="dse" item="5141" />
		</border>
	)xml", warnings);

	GroundBrush* grass = loadXmlGroundBrush(R"xml(
		<brush name="grass" type="ground" lookid="4526" z-order="3500">
			<item id="4526" chance="1" />
			<border align="outer" id="38" />
			<border align="outer" to="none" id="90" />
		</brush>
	)xml", warnings);
	GroundBrush* sea = loadXmlGroundBrush(R"xml(
		<brush name="sea" type="ground" lookid="4608" z-order="6000">
			<item id="4608" chance="1" />
		</brush>
	)xml", warnings);
	GroundBrush* sand = loadXmlGroundBrush(R"xml(
		<brush name="sand" type="ground" lookid="231" z-order="3000">
			<item id="231" chance="1" />
			<border align="inner" to="sea" id="41" ground_equivalent="231">
				<specific keep_border="true">
					<conditions>
						<match_group group="7" edge="s" />
						<match_border id="38" edge="e" />
					</conditions>
					<actions>
						<replace_border id="41" edge="s" with="4661" />
					</actions>
				</specific>
			</border>
		</brush>
	)xml", warnings);
	GroundBrush* cliff = loadXmlGroundBrush(R"xml(
		<brush name="cliff" type="ground" lookid="5100" z-order="7000">
			<item id="5100" chance="1" />
			<border align="outer" to="none" id="91">
				<specific>
					<conditions>
						<match_border id="90" edge="s" />
						<match_border id="91" edge="e" />
					</conditions>
					<actions>
						<delete_borders />
					</actions>
				</specific>
			</border>
		</brush>
	)xml", warnings);
	g_brushes.init();
	REQUIRE(warnings.empty());

	Map map;
	map.convert(MapVersion { MAP_OTBM_2, CLIENT_VERSION_860 }, false);

	// Part A: match_group matches ground-equivalent border 4634 (group 7, align s) in tile->ground,
	// restores base 231, and inserts overlay 4661.
	paintGroundBox(map, sand, 100, 100, 101, 101);
	paintGroundBox(map, sea, 100, 102, 101, 102);
	paintGroundBox(map, grass, 102, 100, 102, 101);

	const Tile* group_tile = map.getTile(101, 101, kFloor);
	REQUIRE(group_tile != nullptr);
	REQUIRE(group_tile->ground != nullptr);
	CHECK(group_tile->ground->getID() == 231);
	CHECK(tileHasItemId(group_tile, 4661));
	CHECK(tileHasItemId(group_tile, 4544));

	// Part B: Void tile (120, 120) with walkable non-border item 5150 receives grass S (outer border 5112, blocking + optional border)
	// and cliff E (outer border 5131); <delete_borders /> deletes the borders and TileOperations::update(tile) clears flags on ground == nullptr.
	std::unique_ptr<Tile> void_seed = map.allocator(map.createTileL(Position(120, 120, kFloor)));
	void_seed->items.push_back(Item::Create(5150));
	TileOperations::update(void_seed.get());
	static_cast<void>(map.setTile(Position(120, 120, kFloor), std::move(void_seed)));

	paintGroundBox(map, grass, 120, 121, 120, 121);
	const Tile* void_before = map.getTile(120, 120, kFloor);
	REQUIRE(void_before != nullptr);
	CHECK(void_before->isBlocking());
	CHECK(void_before->hasOptionalBorder());

	paintGroundBox(map, cliff, 121, 120, 121, 120);

	const Tile* void_tile = map.getTile(120, 120, kFloor);
	REQUIRE(void_tile != nullptr);
	CHECK(void_tile->ground == nullptr);
	CHECK(void_tile->items.size() == 1);
	CHECK(tileHasItemId(void_tile, 5150));
	CHECK_FALSE(void_tile->isBlocking());
	CHECK_FALSE(void_tile->hasOptionalBorder());
}

TEST_CASE("Case 4 & 5: Outer void borders and doodads with ITEM_GROUP_GROUND survive OTBM roundtrip", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(101, "earth", ITEM_GROUP_GROUND, flagMask(ItemFlag::Unpassable) | flagMask(ItemFlag::FullTile));
	defineItem(459, "ramp", ITEM_GROUP_GROUND);
	defineItem(3139, "dark wooden floor", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(3140, 12, ITEM_GROUP_GROUND, "dark wooden floor border");

	std::vector<std::string> warnings;
	loadXmlBorder(R"xml(
		<border id="40">
			<borderitem edge="n" item="3145" />
			<borderitem edge="s" item="3147" />
			<borderitem edge="e" item="3144" />
			<borderitem edge="w" item="3146" />
			<borderitem edge="dnw" item="3148" />
			<borderitem edge="dne" item="3149" />
			<borderitem edge="dsw" item="3150" />
			<borderitem edge="dse" item="3151" />
			<borderitem edge="cne" item="3142" />
			<borderitem edge="cnw" item="3143" />
			<borderitem edge="cse" item="3140" />
			<borderitem edge="csw" item="3141" />
		</border>
	)xml", warnings);
	GroundBrush* dark_wood = loadXmlGroundBrush(R"xml(
		<brush name="dark wooden floor" type="ground" lookid="3139" z-order="8500">
			<item id="3139" chance="1" />
			<border align="outer" to="none" id="40" />
			<friend name="all" />
		</brush>
	)xml", warnings);
	g_brushes.init();
	REQUIRE(warnings.empty());

	Map map;
	map.convert(MapVersion { MAP_OTBM_2, CLIENT_VERSION_860 }, false);
	paintGroundBox(map, dark_wood, 100, 100, 101, 101);

	// Also place an ITEM_GROUP_GROUND doodad (459) in tile->items above ground 101.
	Tile* ramp_tile = map.getOrCreateTile(Position(110, 110, kFloor));
	ramp_tile->setGroundFast(Item::Create(101));
	ramp_tile->addChildItemFast(Item::Create(459));

	const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "test_void_border_and_doodad.otbm";
	Map reloaded;
	saveAndReloadMap(map, reloaded, tmp);

	// Void tile north of dark wooden floor has outer border 3147 in items and ground == nullptr.
	const Tile* void_north = reloaded.getTile(100, 99, kFloor);
	REQUIRE(void_north != nullptr);
	CHECK(void_north->ground == nullptr);
	CHECK(tileHasItemId(void_north, 3147));

	// Painting dark wooden floor onto (100, 99) after reload replaces void border with ground=3139 and cleans 3147.
	paintGroundBox(reloaded, dark_wood, 100, 99, 100, 99);
	const Tile* filled = reloaded.getTile(100, 99, kFloor);
	REQUIRE(filled != nullptr);
	REQUIRE(filled->ground != nullptr);
	CHECK(filled->ground->getID() == 3139);
	CHECK_FALSE(tileHasItemId(filled, 3147));

	// Doodad 459 must remain in items and must not overwrite ground 101.
	const Tile* ramp_reloaded = reloaded.getTile(110, 110, kFloor);
	REQUIRE(ramp_reloaded != nullptr);
	REQUIRE(ramp_reloaded->ground != nullptr);
	CHECK(ramp_reloaded->ground->getID() == 101);
	CHECK(tileHasItemId(ramp_reloaded, 459));
}

TEST_CASE("Case 6: Real data/760 dataset binds id+ground_equivalent brushes cleanly while keeping shared 3189 unbound", "[ground_border_roundtrip]") {
	const std::filesystem::path data760 = std::filesystem::path(RME_SOURCE_DIR) / "data" / "760";
	REQUIRE(std::filesystem::exists(data760 / "items.otb"));
	REQUIRE(std::filesystem::exists(data760 / "materials.xml"));

	ScopedEditorEnv env;
	wxString error;
	std::vector<std::string> warnings;

	ItemDefinitionLoadInput otb_input;
	otb_input.otb_path = FileName(wxString((data760 / "items.otb").wstring()));
	ItemDefinitionFragments fragments;
	OtbItemParser otb_parser;
	REQUIRE(otb_parser.parse(otb_input, fragments, error, warnings));

	std::vector<ResolvedItemDefinitionRow> rows;
	rows.reserve(fragments.otb.size());
	for (const auto& [server_id, otb] : fragments.otb) {
		ResolvedItemDefinitionRow row;
		row.server_id = server_id;
		row.client_id = otb.client_id;
		row.group = otb.group;
		row.type = otb.type;
		row.flags = otb.flags;
		row.volume = otb.volume;
		row.max_text_len = otb.max_text_len;
		row.slot_position = otb.slot_position;
		row.weapon_type = otb.weapon_type;
		row.classification = otb.classification;
		row.weight = otb.weight;
		row.attack = otb.attack;
		row.defense = otb.defense;
		row.armor = otb.armor;
		row.charges = otb.charges;
		row.rotate_to = otb.rotate_to;
		row.way_speed = otb.way_speed;
		row.always_on_top_order = otb.always_on_top_order;
		row.name = otb.name;
		row.description = otb.description;
		rows.push_back(std::move(row));
	}
	ItemDefinitionStoreBuilder::build(g_item_definitions, fragments.version, rows);

	std::vector<std::string> mat_warnings;
	if (!g_materials.loadMaterials(FileName(wxString((data760 / "materials.xml").wstring())), error, mat_warnings)) {
		FAIL("g_materials.loadMaterials failed: " << error.ToStdString());
	}
	g_brushes.init();

	for (const std::string& w : mat_warnings) {
		CHECK(w.find("conflicting ground_equivalent") == std::string::npos);
	}

	auto checkBinding = [](uint16_t border_item_id, uint16_t expected_base, std::string_view expected_brush_name) {
		const auto def = g_item_definitions.get(border_item_id);
		REQUIRE(def);
		CHECK(def.isGroundTile());
		CHECK(def.hasFlag(ItemFlag::IsBorder));
		CHECK(def.attribute(ItemAttributeKey::BorderBaseGroundId) == expected_base);
		REQUIRE(def.editorData().brush != nullptr);
		CHECK(def.editorData().brush->getName() == expected_brush_name);
	};

	checkBinding(357, 101, "earth");
	checkBinding(4632, 231, "sand");
	checkBinding(449, 448, "elven wooden floor");
	checkBinding(3186, 3152, "banuta tiled floor");
	checkBinding(3187, 3153, "banuta floor");
	checkBinding(3174, 3177, "banuta pavement square");
	checkBinding(3194, 3196, "banuta pavement round");
	checkBinding(778, 777, "sandstone");

	// Shared non-ground corner 3189 (border 23, 24, 55) must keep BorderBaseGroundId == 0.
	const auto def3189 = g_item_definitions.get(3189);
	REQUIRE(def3189);
	CHECK_FALSE(def3189.isGroundTile());
	CHECK(def3189.attribute(ItemAttributeKey::BorderBaseGroundId) == 0);

	// Earth optional border 371 keeps BorderBaseGroundId == 0 so void optional tiles stay groundless.
	const auto def371 = g_item_definitions.get(371);
	REQUIRE(def371);
	CHECK(def371.isGroundTile());
	CHECK(def371.hasFlag(ItemFlag::IsBorder));
	CHECK(def371.attribute(ItemAttributeKey::BorderBaseGroundId) == 0);

	// Paint real 7.60 earth brush, save OTBM, reload, and merge adjacent earth cleanly.
	GroundBrush* earth = g_brushes.getBrush("earth")->as<GroundBrush>();
	REQUIRE(earth != nullptr);
	Map map;
	map.convert(MapVersion { MAP_OTBM_1, CLIENT_VERSION_760 }, false);
	paintGroundBox(map, earth, 100, 100, 102, 102);

	const Tile* corner_before = map.getTile(102, 102, kFloor);
	REQUIRE(corner_before != nullptr);
	REQUIRE(corner_before->ground != nullptr);
	CHECK(corner_before->ground->getID() == 364);
	CHECK(corner_before->items.empty());

	const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "test_760_real_data_roundtrip.otbm";
	Map reloaded;
	saveAndReloadMap(map, reloaded, tmp);

	const Tile* corner_reloaded = reloaded.getTile(102, 102, kFloor);
	REQUIRE(corner_reloaded != nullptr);
	REQUIRE(corner_reloaded->ground != nullptr);
	CHECK(corner_reloaded->ground->getID() == 364);
	CHECK(corner_reloaded->items.empty());
	CHECK(corner_reloaded->getGroundBrush() == earth);

	paintGroundBox(reloaded, earth, 100, 103, 102, 103);
	const Tile* merged_south = reloaded.getTile(101, 102, kFloor);
	REQUIRE(merged_south != nullptr);
	REQUIRE(merged_south->ground != nullptr);
	CHECK(merged_south->ground->getID() == 101);
	CHECK(merged_south->items.empty());
}

TEST_CASE("TileOperations::update preserves TILESTATE_OP_BORDER from ground item", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(900, "mountain base", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineItem(901, "optional ground border", ITEM_GROUP_GROUND, flagMask(ItemFlag::IsBorder) | flagMask(ItemFlag::IsOptionalBorder));

	Map map;
	map.convert(MapVersion { MAP_OTBM_2, CLIENT_VERSION_860 }, false);

	std::unique_ptr<Tile> tile = map.allocator(map.createTileL(Position(100, 100, kFloor)));
	tile->ground = Item::Create(901);
	TileOperations::update(tile.get());

	CHECK(tile->hasOptionalBorder());

	tile->ground = Item::Create(900);
	TileOperations::update(tile.get());
	CHECK_FALSE(tile->hasOptionalBorder());
}

TEST_CASE("Specific overlay check runs after cleanup when with_id is also in items_to_match", "[ground_border_roundtrip]") {
	ScopedEditorEnv env;
	defineItem(231, "sand", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineItem(4608, "water", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(4632, 12, ITEM_GROUP_GROUND, "water border");
	defineItem(4526, "grass", ITEM_GROUP_GROUND, flagMask(ItemFlag::FullTile));
	defineBorderItems(4542, 12, ITEM_GROUP_NONE, "grass border");
	defineItem(4661, "shallow water", ITEM_GROUP_NONE, flagMask(ItemFlag::AlwaysOnBottom) | flagMask(ItemFlag::IsBorder));

	std::vector<std::string> warnings;
	loadXmlBorder(R"xml(
		<border id="38">
			<borderitem edge="n" item="4542" />
			<borderitem edge="s" item="4543" />
			<borderitem edge="e" item="4661" />
			<borderitem edge="w" item="4545" />
			<borderitem edge="cnw" item="4546" />
			<borderitem edge="cne" item="4547" />
			<borderitem edge="csw" item="4548" />
			<borderitem edge="cse" item="4549" />
			<borderitem edge="dnw" item="4550" />
			<borderitem edge="dne" item="4551" />
			<borderitem edge="dsw" item="4552" />
			<borderitem edge="dse" item="4553" />
		</border>
	)xml", warnings);
	loadXmlBorder(R"xml(
		<border id="41">
			<borderitem edge="n" item="4632" />
			<borderitem edge="e" item="4635" />
			<borderitem edge="s" item="4634" />
			<borderitem edge="w" item="4633" />
			<borderitem edge="cnw" item="4643" />
			<borderitem edge="cne" item="4642" />
			<borderitem edge="csw" item="4641" />
			<borderitem edge="cse" item="4640" />
			<borderitem edge="dnw" item="4639" />
			<borderitem edge="dne" item="4638" />
			<borderitem edge="dsw" item="4637" />
			<borderitem edge="dse" item="4636" />
		</border>
	)xml", warnings);
	GroundBrush* grass = loadXmlGroundBrush(R"xml(
		<brush name="grass" type="ground" lookid="4526" z-order="3500">
			<item id="4526" chance="1" />
			<border align="outer" id="38" />
		</brush>
	)xml", warnings);
	GroundBrush* sea = loadXmlGroundBrush(R"xml(
		<brush name="sea" type="ground" lookid="4608" z-order="6000">
			<item id="4608" chance="1" />
		</brush>
	)xml", warnings);
	GroundBrush* sand = loadXmlGroundBrush(R"xml(
		<brush name="sand" type="ground" lookid="231" z-order="3000">
			<item id="231" chance="1" />
			<border align="inner" to="sea" id="41" ground_equivalent="231">
				<specific keep_border="false">
					<conditions>
						<match_border id="41" edge="s" />
						<match_border id="38" edge="e" />
					</conditions>
					<actions>
						<replace_border id="41" edge="s" with="4661" />
					</actions>
				</specific>
			</border>
		</brush>
	)xml", warnings);
	g_brushes.init();
	REQUIRE(warnings.empty());

	Map map;
	map.convert(MapVersion { MAP_OTBM_2, CLIENT_VERSION_860 }, false);
	paintGroundBox(map, sand, 100, 100, 100, 100);
	paintGroundBox(map, sea, 100, 101, 100, 101);
	paintGroundBox(map, grass, 101, 100, 101, 100);

	const Tile* tile = map.getTile(100, 100, kFloor);
	REQUIRE(tile != nullptr);
	REQUIRE(tile->ground != nullptr);
	CHECK(tile->ground->getID() == 231);
	CHECK(tileHasItemId(tile, 4661));
	CHECK(std::ranges::count_if(tile->items, [](const auto& item) { return item && item->getID() == 4661; }) == 1);
}
