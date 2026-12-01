#include "brushes/creator/brush_creator_model.h"
#include "ext/pugixml.hpp"
#include "io/brush_creator_files.h"
#include "io/brush_creator_xml.h"
#include "io/collection_tileset_xml.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

using namespace BrushCreator;

namespace {

	std::string Xml(const pugi::xml_node& node) {
		std::ostringstream out;
		node.print(out, "", pugi::format_raw);
		return out.str();
	}

} // namespace

TEST_CASE("candidate pools keep items no brush or border uses", "[brush_creator]") {
	ItemFacts border_piece { .id = 100, .border_like = true };
	REQUIRE(InPool(Pool::UnregisteredBorders, border_piece));
	REQUIRE_FALSE(InPool(Pool::UnassignedGrounds, border_piece));

	ItemFacts registered = border_piece;
	registered.registered_border = true;
	REQUIRE_FALSE(InPool(Pool::UnregisteredBorders, registered));

	ItemFacts in_doodad = border_piece;
	in_doodad.in_doodad_brush = true;
	REQUIRE_FALSE(InPool(Pool::UnregisteredBorders, in_doodad));

	ItemFacts ground { .id = 200, .ground = true };
	REQUIRE(InPool(Pool::UnassignedGrounds, ground));
	REQUIRE_FALSE(InPool(Pool::UnregisteredBorders, ground));
	ground.in_doodad_brush = true; // a doodad placing a ground does not assign it
	REQUIRE(InPool(Pool::UnassignedGrounds, ground));
	ground.in_brush = true;
	REQUIRE_FALSE(InPool(Pool::UnassignedGrounds, ground));

	REQUIRE(Label(Pool::UnassignedGrounds) == "Unassigned grounds");
}

TEST_CASE("candidates are grouped in runs of consecutive ids", "[brush_creator]") {
	const auto groups = GroupConsecutive({ 12, 10, 11, 20, 11, 22, 21, 40 });
	REQUIRE(groups == std::vector<std::vector<uint16_t>> { { 10, 11, 12 }, { 20, 21, 22 }, { 40 } });
	REQUIRE(GroupConsecutive({}).empty());
}

TEST_CASE("a border draft takes a run in the editor's edge order", "[brush_creator]") {
	std::vector<uint16_t> run;
	for (uint16_t id = 4542; id < 4556; ++id) {
		run.push_back(id);
	}
	const BorderDraft border = SuggestBorder(run);
	REQUIRE(border.at(Edge::N) == 4542);
	REQUIRE(border.at(Edge::W) == 4545);
	REQUIRE(border.at(Edge::CSE) == 4549);
	REQUIRE(border.at(Edge::DSE) == 4553); // ids past the 12th are left out

	const BorderDraft partial = SuggestBorder(std::vector<uint16_t> { 7, 8 });
	REQUIRE(partial.at(Edge::E) == 8);
	REQUIRE_FALSE(partial.at(Edge::S).has_value());
	REQUIRE_FALSE(partial.empty());
	REQUIRE(BorderDraft {}.empty());

	REQUIRE(EdgeKey(Edge::DNW) == "dnw");
	REQUIRE(EdgeLabel(Edge::CNE) == "Corner north-east");
	REQUIRE(AllEdges().size() == EdgeCount);
}

TEST_CASE("ground variants weigh the first item most", "[brush_creator]") {
	const auto variants = SuggestVariants(std::vector<uint16_t> { 300, 301, 302 });
	REQUIRE(variants.size() == 3);
	REQUIRE(variants[0].chance > variants[1].chance);
	REQUIRE(variants[1].chance == variants[2].chance);
	REQUIRE(variants[2].id == 302);
	REQUIRE(variants[0].chance == ChanceForNewItem(true));
	REQUIRE(variants[1].chance == ChanceForNewItem(false));
}

TEST_CASE("a typed chance is a whole number that fits an int", "[brush_creator]") {
	REQUIRE(ParseChance("25") == 25);
	REQUIRE(ParseChance("  2500 ") == 2500);
	REQUIRE(ParseChance("-3") == -3); // parsed; Validate reports it as negative
	REQUIRE_FALSE(ParseChance("").has_value());
	REQUIRE_FALSE(ParseChance("12abc").has_value());
	REQUIRE_FALSE(ParseChance("2.5").has_value());
	REQUIRE_FALSE(ParseChance("99999999999").has_value()); // out of range: never wraps around
	REQUIRE_FALSE(ParseChance("-99999999999").has_value());
}

TEST_CASE("an export is checked before anything is written", "[brush_creator]") {
	const std::vector<std::string> names { "Grass", "sand" };
	const std::vector<uint32_t> borders { 1, 7, 3 };
	REQUIRE(NextBorderId(borders) == 8u);
	REQUIRE(NextBorderId({}) == 1u);
	const std::vector<uint32_t> highest { 5, std::numeric_limits<uint32_t>::max() };
	REQUIRE_FALSE(NextBorderId(highest).has_value()); // never wraps around to 0

	ExportInput input;
	input.existing_brush_names = names;
	input.existing_border_ids = borders;
	REQUIRE(Validate(input).size() == 1); // nothing chosen

	input.export_border = true;
	REQUIRE(Validate(input) == std::vector<std::string> { "The border has no edges: assign at least one item." });
	input.border.set(Edge::N, 100);
	REQUIRE(Validate(input).empty());

	input.export_ground = true;
	input.ground.name = "  grass ";
	input.ground.variants = { { 300, 0 }, { 300, -1 } };
	input.ground.z_order = -5;
	const auto problems = Validate(input);
	REQUIRE(problems == std::vector<std::string> {
		"A brush named \"grass\" already exists.",
		"Item 300 is listed twice in the ground brush.",
		"Item 300 has a negative chance.",
		"At least one ground item needs a chance above 0.",
		"The z-order cannot be negative.",
	});

	input.ground.name = "new grass";
	input.ground.variants = { { 300, 2500 }, { 301, 25 } };
	input.ground.z_order = 3000;
	input.ground.use_border = true;
	REQUIRE(Validate(input).empty());

	input.export_border = false;
	REQUIRE(Validate(input) == std::vector<std::string> { "\"Use the border\" needs the border to be exported together with the ground." });

	input.export_border = true;
	input.ground.variants = { { .id = 300, .chance = 2500 }, { .id = 1072, .chance = 25, .is_ground = false } };
	REQUIRE(Validate(input) == std::vector<std::string> { "Item 1072 is not a ground item." });
	input.ground.variants = { { .id = 300, .chance = 2500 }, { .id = 4515, .chance = 25, .in_other_brush = true } };
	REQUIRE(Validate(input) == std::vector<std::string> { "Item 4515 already belongs to another brush." });
	input.ground.variants = { { .id = 300, .chance = 2500 }, { .id = 301, .chance = std::nullopt } };
	REQUIRE(Validate(input) == std::vector<std::string> { "Item 301 needs a whole number as its chance." });

	input.export_border = false;
	input.ground.use_border = false;
	input.ground.name = " ";
	input.ground.variants.clear();
	REQUIRE(Validate(input) == std::vector<std::string> { "The ground brush needs a name.", "The ground brush has no items: add at least one." });
}

TEST_CASE("the export writes the editor's own border and ground XML", "[brush_creator]") {
	pugi::xml_document doc;
	pugi::xml_node materials = doc.append_child("materials");

	BorderDraft border;
	border.set(Edge::N, 4542);
	border.set(Edge::CNW, 4546);
	BrushCreatorXml::AppendBorder(materials, 9, border, "new grass");

	GroundDraft ground { .name = "new grass", .variants = { { 300, 2500 }, { 301, 25 } }, .z_order = 3000 };
	BrushCreatorXml::AppendGroundBrush(materials, ground, 9u);
	BrushCreatorXml::AppendGroundBrush(materials, ground, std::nullopt);

	REQUIRE(Xml(materials) ==
		"<materials><!-- new grass -->"
		"<border id=\"9\"><borderitem edge=\"n\" item=\"4542\" /><borderitem edge=\"cnw\" item=\"4546\" /></border>"
		"<brush name=\"new grass\" type=\"ground\" server_lookid=\"300\" z-order=\"3000\">"
		"<item id=\"300\" chance=\"2500\" /><item id=\"301\" chance=\"25\" /><border align=\"outer\" id=\"9\" /></brush>"
		"<brush name=\"new grass\" type=\"ground\" server_lookid=\"300\" z-order=\"3000\">"
		"<item id=\"300\" chance=\"2500\" /><item id=\"301\" chance=\"25\" /></brush>"
		"</materials>");
}

TEST_CASE("new entries go next to the files a materials.xml section loads", "[brush_creator]") {
	pugi::xml_document doc;
	REQUIRE(doc.load(
		"<materials>"
		"<borders><include folder=\"borders\" /></borders>"
		"<brushes><include file=\"data/brushes.xml\" /><include file=\"more.xml\" /></brushes>"
		"</materials>"
	));
	pugi::xml_node materials = doc.child("materials");

	using Kind = BrushCreatorXml::SectionTarget::Kind;
	const auto borders = BrushCreatorXml::ResolveSectionTarget(materials, "borders");
	REQUIRE(borders.kind == Kind::Folder);
	REQUIRE(borders.relative_dir == "borders/");

	const auto brushes = BrushCreatorXml::ResolveSectionTarget(materials, "brushes");
	REQUIRE(brushes.kind == Kind::File);
	REQUIRE(brushes.relative_dir == "data/");

	REQUIRE(BrushCreatorXml::ResolveSectionTarget(materials, "tilesets").kind == Kind::None);

	// A file-only section gets one include for the creator file, once.
	REQUIRE(BrushCreatorXml::EnsureCreatorInclude(materials, "brushes", brushes.relative_dir));
	REQUIRE_FALSE(BrushCreatorXml::EnsureCreatorInclude(materials, "brushes", brushes.relative_dir));
	REQUIRE(Xml(materials.child("brushes")) ==
		"<brushes><include file=\"data/brushes.xml\" /><include file=\"more.xml\" /><include file=\"data/brush_creator.xml\" /></brushes>");
}

TEST_CASE("new pools find borderless grounds and mountain pieces", "[brush_creator]") {
	ItemFacts borderless { .id = 300, .ground = true, .in_brush = true, .in_borderless_ground_brush = true };
	REQUIRE(InPool(Pool::GroundsWithoutBorder, borderless));
	REQUIRE_FALSE(InPool(Pool::UnassignedGrounds, borderless));
	borderless.unpassable = true; // only walkable grounds
	REQUIRE_FALSE(InPool(Pool::GroundsWithoutBorder, borderless));
	REQUIRE_FALSE(InPool(Pool::GroundsWithoutBorder, ItemFacts { .id = 301, .ground = true, .in_brush = true }));

	ItemFacts mountain { .id = 400, .ground = true, .unpassable = true, .blocks_missiles = true };
	REQUIRE(InPool(Pool::MountainPieces, mountain));
	ItemFacts mountain_border { .id = 401, .border_like = true, .unpassable = true, .blocks_missiles = true };
	REQUIRE(InPool(Pool::MountainPieces, mountain_border));
	ItemFacts wall_like { .id = 402, .unpassable = true, .blocks_missiles = true }; // neither ground nor border-like
	REQUIRE_FALSE(InPool(Pool::MountainPieces, wall_like));
	ItemFacts window = mountain;
	window.blocks_missiles = false;
	REQUIRE_FALSE(InPool(Pool::MountainPieces, window));
	ItemFacts used = mountain;
	used.in_brush = true;
	REQUIRE_FALSE(InPool(Pool::MountainPieces, used));
	used = mountain;
	used.in_doodad_brush = true;
	REQUIRE_FALSE(InPool(Pool::MountainPieces, used));

	REQUIRE(AllPools().size() == 4);
	REQUIRE(Label(Pool::MountainPieces) == "Mountain pieces");
}

TEST_CASE("candidates can be grouped by name", "[brush_creator]") {
	const std::vector<NamedItem> items {
		{ 30, "Stone Wall" },
		{ 12, "stone wall " },
		{ 20, "mountain" },
		{ 12, "stone wall" },
		{ 5, "" },
		{ 7, "  " },
		{ 25, "Mountain" },
	};
	REQUIRE(GroupByName(items) == std::vector<std::vector<uint16_t>> { { 5 }, { 7 }, { 12, 30 }, { 20, 25 } });
	REQUIRE(GroupByName({}).empty());
}

TEST_CASE("a wall draft is checked per alignment", "[brush_creator]") {
	REQUIRE(AllWallAlignments().size() == WallAlignmentCount);
	REQUIRE(WallAlignmentKey(WallAlignment::Corner) == "corner");
	REQUIRE(WallAlignmentKey(WallAlignment::SouthT) == "south T");
	REQUIRE(WallAlignmentKey(WallAlignment::NortheastDiagonal) == "northeast diagonal");
	REQUIRE(WallAlignmentLabel(WallAlignment::EastEnd) == "East end");

	const std::vector<std::string> names { "stone wall" };
	ExportInput input;
	input.existing_brush_names = names;
	input.export_wall = true;
	REQUIRE(Validate(input) == std::vector<std::string> { "The wall brush needs a name.", "The wall brush has no items: add at least one." });

	input.wall.name = "Stone Wall";
	input.wall.at(WallAlignment::Horizontal) = { { .id = 1050, .chance = 500 }, { .id = 1052, .chance = 0 } };
	input.wall.at(WallAlignment::Vertical) = { { .id = 1049, .chance = 0 } };
	input.wall.at(WallAlignment::Pole) = {
		{ .id = 1050, .chance = 10 },
		{ .id = 1060, .chance = std::nullopt },
		{ .id = 1061, .chance = -1, .is_ground = true, .in_other_brush = true },
	};
	REQUIRE(input.wall.LookId() == 1050);
	REQUIRE(Validate(input) == std::vector<std::string> {
		"A brush named \"Stone Wall\" already exists.",
		"The \"vertical\" alignment needs an item with a chance above 0.",
		"Item 1050 is listed twice in the wall brush.",
		"Item 1060 needs a whole number as its chance.",
		"Item 1061 has a negative chance.",
		"Item 1061 is a ground item, not a wall piece.",
		"Item 1061 already belongs to another brush.",
	});

	input.wall.name = "new wall";
	input.wall.at(WallAlignment::Vertical) = { { .id = 1049, .chance = 400 } };
	input.wall.at(WallAlignment::Pole).clear();
	REQUIRE(Validate(input).empty());
	REQUIRE(WallDraft {}.empty());
	REQUIRE_FALSE(WallDraft {}.LookId().has_value());
}

TEST_CASE("a doodad draft is checked like a ground brush plus its thickness", "[brush_creator]") {
	const auto suggested = SuggestDoodadItems(std::vector<uint16_t> { 2707, 2708 });
	REQUIRE(suggested.size() == 2);
	REQUIRE(suggested[1].id == 2708);
	REQUIRE(suggested[1].chance == kDoodadItemChance);

	ExportInput input;
	input.export_doodad = true;
	input.doodad.name = "trees";
	input.doodad.items = { { 2707, 0 }, { 2707, std::nullopt } };
	input.doodad.thickness = 0;
	REQUIRE(Validate(input) == std::vector<std::string> {
		"Item 2707 is listed twice in the doodad brush.",
		"Item 2707 needs a whole number as its chance.",
		"At least one doodad item needs a chance above 0.",
		"The thickness must be a/b with 1 <= a <= b <= 100.",
	});

	input.doodad.items = suggested;
	input.doodad.thickness = 12;
	REQUIRE(Validate(input).empty());
	input.doodad.thickness = 50;
	input.doodad.thickness_ceiling = 25; // a above b
	REQUIRE(Validate(input).size() == 1);
	input.doodad.thickness = 25;
	input.doodad.thickness_ceiling = 101;
	REQUIRE(Validate(input).size() == 1);

	input.doodad.thickness_ceiling = 100;
	input.doodad.items.clear();
	REQUIRE(Validate(input) == std::vector<std::string> { "The doodad brush has no items: add at least one." });
}

TEST_CASE("brushes of one export have different names and valid tilesets", "[brush_creator]") {
	const std::vector<std::string> terrain { "Nature", "City Walls" };
	const std::vector<std::string> doodad { "Nature" };
	ExportInput input;
	input.existing_terrain_tilesets = terrain;
	input.existing_doodad_tilesets = doodad;
	input.export_ground = true;
	input.ground.name = "marsh";
	input.ground.variants = { { 300, 2500 } };
	input.export_wall = true;
	input.wall.name = "Marsh";
	input.wall.at(WallAlignment::Horizontal) = { { .id = 1050, .chance = 500 } };
	input.export_doodad = true;
	input.doodad.name = "reeds";
	input.doodad.items = { { 2707, 10 } };
	REQUIRE(Validate(input) == std::vector<std::string> { "Two brushes in this export are named \"Marsh\"." });

	input.wall.name = "marsh wall";
	input.ground_tileset = { TilesetTarget::Mode::Existing, "nature" };
	input.wall_tileset = { TilesetTarget::Mode::New, "  " };
	input.doodad_tileset = { TilesetTarget::Mode::New, "NATURE" };
	REQUIRE(Validate(input) == std::vector<std::string> {
		"The new tileset of the wall brush needs a name.",
		"A Doodad tileset named \"NATURE\" already exists: choose it from the list instead.",
	});

	input.wall_tileset = { TilesetTarget::Mode::Existing, "Snow" };
	input.doodad_tileset = { TilesetTarget::Mode::New, "Marsh" };
	REQUIRE(Validate(input) == std::vector<std::string> { "The Terrain tileset \"Snow\" does not exist." });
	input.wall_tileset = { TilesetTarget::Mode::New, "Marsh" }; // a new Terrain tileset may share a Doodad tileset's name
	REQUIRE(Validate(input).empty());
	input.export_wall = false; // the target of a brush that is not exported is not checked
	input.wall_tileset = { TilesetTarget::Mode::Existing, "Snow" };
	REQUIRE(Validate(input).empty());

	REQUIRE(PaletteName(TilesetPalette::Doodad) == "Doodad");
	REQUIRE(ExportSummary(input, 9u) == "border 9, ground brush \"marsh\" and doodad brush \"reeds\"");
	input.export_doodad = false;
	REQUIRE(ExportSummary(input, std::nullopt) == "ground brush \"marsh\"");
}

TEST_CASE("the export writes the editor's own wall and doodad XML", "[brush_creator]") {
	pugi::xml_document doc;
	pugi::xml_node materials = doc.append_child("materials");

	WallDraft wall { .name = "marsh wall" };
	wall.at(WallAlignment::Vertical) = { { .id = 1049, .chance = 400 } };
	wall.at(WallAlignment::Horizontal) = { { .id = 1050, .chance = 500 }, { .id = 1052, .chance = 0 } };
	wall.at(WallAlignment::SouthT) = { { .id = 1060, .chance = 1 } };
	BrushCreatorXml::AppendWallBrush(materials, wall);

	DoodadDraft doodad { .name = "reeds", .items = { { 2707, 10 }, { 2708, 5 } }, .on_blocking = true, .thickness = 12 };
	BrushCreatorXml::AppendDoodadBrush(materials, doodad);

	REQUIRE(Xml(materials) ==
		"<materials>"
		"<brush name=\"marsh wall\" type=\"wall\" server_lookid=\"1050\">"
		"<wall type=\"horizontal\"><item id=\"1050\" chance=\"500\" /><item id=\"1052\" chance=\"0\" /></wall>"
		"<wall type=\"vertical\"><item id=\"1049\" chance=\"400\" /></wall>"
		"<wall type=\"south T\"><item id=\"1060\" chance=\"1\" /></wall>"
		"</brush>"
		"<brush name=\"reeds\" type=\"doodad\" server_lookid=\"2707\" draggable=\"true\" on_blocking=\"true\" one_size=\"false\" "
		"redo_borders=\"false\" thickness=\"12/100\"><item id=\"2707\" chance=\"10\" /><item id=\"2708\" chance=\"5\" /></brush>"
		"</materials>");

	pugi::xml_document tileset_doc;
	BrushCreatorXml::InitTilesetDocument(tileset_doc, "Marsh");
	std::ostringstream out;
	tileset_doc.save(out, "", pugi::format_raw);
	REQUIRE(out.str() == "<?xml version=\"1.0\" encoding=\"utf-8\"?><tileset name=\"Marsh\" />");
}

TEST_CASE("a new tileset gets an include in palettes.xml unless one covers it", "[brush_creator]") {
	pugi::xml_document doc;
	REQUIRE(doc.load(
		"<palettes>"
		"<palette name=\"Terrain\"><tileset><include file=\"tilesets/terrain/Nature.xml\" /></tileset></palette>"
		"<palette name=\"Doodad\"><tileset><include folder=\"tilesets\\Doodad\" /></tileset></palette>"
		"</palettes>"
	));
	const pugi::xml_node root = rme::collection::PalettesRoot(doc);
	REQUIRE(std::string(root.name()) == "palettes");

	using rme::collection::EnsurePaletteTilesetInclude;
	REQUIRE(EnsurePaletteTilesetInclude(root, "terrain", "tilesets/terrain/Marsh.xml"));
	REQUIRE_FALSE(EnsurePaletteTilesetInclude(root, "Terrain", "tilesets\\Terrain\\marsh.xml")); // same file
	REQUIRE_FALSE(EnsurePaletteTilesetInclude(root, "Doodad", "tilesets/doodad/Marsh.xml")); // the folder loads it
	REQUIRE(EnsurePaletteTilesetInclude(root, "Item", "tilesets/item/Marsh.xml")); // a missing palette is added
	REQUIRE(Xml(root) ==
		"<palettes>"
		"<palette name=\"Terrain\"><tileset><include file=\"tilesets/terrain/Nature.xml\" /><include file=\"tilesets/terrain/Marsh.xml\" /></tileset></palette>"
		"<palette name=\"Doodad\"><tileset><include folder=\"tilesets\\Doodad\" /></tileset></palette>"
		"<palette name=\"Item\"><tileset><include file=\"tilesets/item/Marsh.xml\" /></tileset></palette>"
		"</palettes>");

	// materials.xml <tilesets> must declare the file too; a folder include reaches subfolders only with
	// subfolders="true", as the material loader reads it.
	pugi::xml_document materials_doc;
	REQUIRE(materials_doc.load("<materials><tilesets><include folder=\"tilesets/\" /></tilesets></materials>"));
	pugi::xml_node tilesets = materials_doc.child("materials").child("tilesets");
	using rme::collection::SectionIncludesFile;
	REQUIRE(SectionIncludesFile(tilesets, "tilesets/Marsh.xml"));
	REQUIRE_FALSE(SectionIncludesFile(tilesets, "tilesets/terrain/Marsh.xml"));
	REQUIRE(rme::collection::EnsureSectionFileInclude(tilesets, "tilesets/terrain/Marsh.xml"));
	REQUIRE_FALSE(rme::collection::EnsureSectionFileInclude(tilesets, "tilesets/terrain/Marsh.xml"));
	tilesets.child("include").append_attribute("subfolders").set_value(true);
	REQUIRE(SectionIncludesFile(tilesets, "tilesets/doodad/Reeds.xml"));
	REQUIRE(Xml(tilesets) == "<tilesets><include folder=\"tilesets/\" subfolders=\"true\" /><include file=\"tilesets/terrain/Marsh.xml\" /></tilesets>");

	pugi::xml_document shallow;
	REQUIRE(shallow.load("<palettes><palette name=\"Terrain\"><tileset><include folder=\"tilesets\" /></tileset></palette></palettes>"));
	REQUIRE(EnsurePaletteTilesetInclude(shallow.child("palettes"), "Terrain", "tilesets/terrain/Marsh.xml"));
}

TEST_CASE("edges are laid out where their pieces lie around the ground", "[brush_creator]") {
	// A tile whose north neighbour is the ground takes "n": it lies south of the ground.
	CHECK(PreviewCell(Edge::N).row == 2);
	CHECK(PreviewCell(Edge::N).column == 1);
	CHECK(PreviewCell(Edge::S).row == 0);
	CHECK(PreviewCell(Edge::W).column == 2);
	CHECK(PreviewCell(Edge::E).column == 0);
	CHECK((PreviewCell(Edge::CNW).row == 2 && PreviewCell(Edge::CNW).column == 2));
	CHECK((PreviewCell(Edge::CSE).row == 0 && PreviewCell(Edge::CSE).column == 0));
	CHECK(PreviewCell(Edge::DNW).inner);
	CHECK_FALSE(PreviewCell(Edge::CNW).inner);

	// Every edge has its own cell, and none takes the ground's place (1/1 of the outer block).
	std::set<std::tuple<bool, int, int>> cells;
	for (const Edge edge : AllEdges()) {
		const EdgeCell cell = PreviewCell(edge);
		CHECK(cells.insert({ cell.inner, cell.row, cell.column }).second);
		CHECK_FALSE((!cell.inner && cell.row == 1 && cell.column == 1));
	}
}

TEST_CASE("cells are named as in BME and show the opposite outer piece", "[brush_creator]") {
	// The cell above the ground is named "n" and shows the "s" piece, which lies there.
	CHECK(PreviewLabel(Edge::S) == "n");
	CHECK(PreviewCell(Edge::S).row == 0);
	CHECK(PreviewLabel(Edge::CSE) == "cnw");
	CHECK((PreviewCell(Edge::CSE).row == 0 && PreviewCell(Edge::CSE).column == 0));
	CHECK(PreviewLabel(Edge::E) == "w");
	CHECK(PreviewCell(Edge::E).column == 0);
	CHECK(PreviewLabel(Edge::DNW) == "dnw");
}

namespace {

	// A 32x32 mask with the given rectangles opaque (x0, y0, x1, y1 inclusive).
	PieceMask MaskWith(std::initializer_list<std::array<int, 4>> rects) {
		PieceMask mask { .width = 32, .height = 32, .opaque = std::vector<bool>(32 * 32, false) };
		for (const auto& [x0, y0, x1, y1] : rects) {
			for (int y = y0; y <= y1; ++y) {
				for (int x = x0; x <= x1; ++x) {
					mask.opaque[static_cast<size_t>(y * 32 + x)] = true;
				}
			}
		}
		return mask;
	}

} // namespace

TEST_CASE("a border piece's shape tells its edge", "[brush_creator]") {
	CHECK(ClassifyBorderPiece(MaskWith({ { 0, 0, 31, 5 } })) == Edge::N);
	CHECK(ClassifyBorderPiece(MaskWith({ { 0, 26, 31, 31 } })) == Edge::S);
	CHECK(ClassifyBorderPiece(MaskWith({ { 26, 0, 31, 31 } })) == Edge::E);
	CHECK(ClassifyBorderPiece(MaskWith({ { 0, 0, 5, 31 } })) == Edge::W);
	CHECK(ClassifyBorderPiece(MaskWith({ { 0, 0, 31, 5 }, { 0, 0, 5, 31 } })) == Edge::DNW);
	CHECK(ClassifyBorderPiece(MaskWith({ { 0, 26, 31, 31 }, { 26, 0, 31, 31 } })) == Edge::DSE);
	CHECK(ClassifyBorderPiece(MaskWith({ { 0, 0, 5, 5 } })) == Edge::CNW);
	CHECK(ClassifyBorderPiece(MaskWith({ { 27, 27, 31, 31 } })) == Edge::CSE);
	// A full tile, an empty sprite and two opposite sides say nothing.
	CHECK_FALSE(ClassifyBorderPiece(MaskWith({ { 0, 0, 31, 31 } })).has_value());
	CHECK_FALSE(ClassifyBorderPiece(MaskWith({})).has_value());
	CHECK_FALSE(ClassifyBorderPiece(MaskWith({ { 0, 0, 31, 5 }, { 0, 26, 31, 31 } })).has_value());
}

TEST_CASE("pieces go to the edge their shape shows, the rest fill free edges", "[brush_creator]") {
	const std::vector<uint16_t> group { 10, 11, 12, 13 };
	const std::vector<std::optional<PieceMask>> masks {
		MaskWith({ { 0, 26, 31, 31 } }), // s
		MaskWith({ { 0, 0, 31, 5 } }), // n
		std::nullopt, // unreadable
		MaskWith({ { 0, 0, 31, 5 } }), // a second n
	};
	const BorderSuggestion suggestion = SuggestBorderByShape(group, masks);
	CHECK(suggestion.draft.at(Edge::S) == 10);
	CHECK(suggestion.draft.at(Edge::N) == 11);
	// 12 and 13 fill the first free edges (e, w) and are reported.
	CHECK(suggestion.draft.at(Edge::E) == 12);
	CHECK(suggestion.draft.at(Edge::W) == 13);
	CHECK(suggestion.unsure == std::vector<uint16_t> { 12, 13 });
}

TEST_CASE("every click on a candidate picks it, also on the selected one", "[brush_creator]") {
	CHECK(DecideCandidateClick(std::nullopt, std::nullopt) == CandidateClick::None);
	CHECK(DecideCandidateClick(std::nullopt, size_t { 2 }) == CandidateClick::None);
	CHECK(DecideCandidateClick(size_t { 2 }, std::nullopt) == CandidateClick::Select);
	CHECK(DecideCandidateClick(size_t { 3 }, size_t { 2 }) == CandidateClick::Select);
	// A second click on the selected item picks it again (it can go into several edges).
	CHECK(DecideCandidateClick(size_t { 2 }, size_t { 2 }) == CandidateClick::PickSelected);
	// After a group change the grid has no selection, so the first click on index 0 selects (and picks)
	// instead of being taken for a repeat of the old group's selection.
	CHECK(DecideCandidateClick(size_t { 0 }, std::nullopt) == CandidateClick::Select);
}

TEST_CASE("only ids a brush can store are candidates", "[brush_creator]") {
	CHECK(BrushItemId(100) == uint16_t { 100 });
	CHECK(BrushItemId(65535) == uint16_t { 65535 });
	// A wider server id would be cut to another item (65536 -> 0, 70000 -> 4464): it is left out.
	CHECK_FALSE(BrushItemId(65536).has_value());
	CHECK_FALSE(BrushItemId(70000).has_value());
}

TEST_CASE("the chances of one pool must fit the loaders' int total", "[brush_creator]") {
	constexpr int kMax = std::numeric_limits<int>::max();
	const auto has_total_problem = [](const ExportInput& input) {
		return std::ranges::any_of(Validate(input), [](const std::string& problem) { return problem.find("add up to more than") != std::string::npos; });
	};

	ExportInput ground_input;
	ground_input.export_ground = true;
	ground_input.ground = { .name = "big", .variants = { { 300, kMax }, { 301, 0 } } };
	REQUIRE_FALSE(has_total_problem(ground_input)); // exactly INT_MAX still fits
	ground_input.ground.variants[1].chance = 1;
	REQUIRE(has_total_problem(ground_input));

	ExportInput wall_input;
	wall_input.export_wall = true;
	wall_input.wall.name = "big wall";
	wall_input.wall.at(WallAlignment::Horizontal) = { { .id = 400, .chance = kMax }, { .id = 401, .chance = kMax } };
	wall_input.wall.at(WallAlignment::Vertical) = { { .id = 402, .chance = kMax } };
	REQUIRE(has_total_problem(wall_input));
	wall_input.wall.at(WallAlignment::Horizontal).pop_back(); // each alignment is its own pool
	REQUIRE_FALSE(has_total_problem(wall_input));

	ExportInput doodad_input;
	doodad_input.export_doodad = true;
	doodad_input.doodad.name = "big doodad";
	doodad_input.doodad.items = { { .id = 500, .chance = kMax }, { .id = 501, .chance = kMax } };
	REQUIRE(has_total_problem(doodad_input));
}

TEST_CASE("a border label with comment delimiters keeps the XML valid", "[brush_creator]") {
	REQUIRE(BrushCreatorXml::CommentText("plain") == "plain");
	REQUIRE(BrushCreatorXml::CommentText("a--b") == "a- -b");
	REQUIRE(BrushCreatorXml::CommentText("a---") == "a- - - ");
	REQUIRE(BrushCreatorXml::CommentText("Grass --> <") == "Grass - -> <");

	pugi::xml_document doc;
	pugi::xml_node materials = doc.append_child("materials");
	BorderDraft border;
	border.set(Edge::N, 4542);
	BrushCreatorXml::AppendBorder(materials, 9, border, "Grass --> <");

	std::ostringstream saved;
	doc.save(saved);
	pugi::xml_document reloaded;
	REQUIRE(reloaded.load(saved.str().c_str(), pugi::parse_default | pugi::parse_comments));
	const pugi::xml_node root = reloaded.child("materials");
	REQUIRE(root.first_child().type() == pugi::node_comment);
	REQUIRE(std::string(root.first_child().value()) == " Grass - -> < ");
	REQUIRE(root.child("border").attribute("id").as_uint() == 9);
	REQUIRE(root.child("border").child("borderitem").attribute("item").as_uint() == 4542);
}

TEST_CASE("include paths with backslashes resolve with forward slashes", "[brush_creator]") {
	pugi::xml_document doc;
	REQUIRE(doc.load(
		R"(<materials>)"
		R"(<borders><include folder="borders\nested" /></borders>)"
		R"(<brushes><include file="data\brushes.xml" /><include file="data\brush_creator.xml" /></brushes>)"
		R"(</materials>)"
	));
	pugi::xml_node materials = doc.child("materials");
	REQUIRE(BrushCreatorXml::ResolveSectionTarget(materials, "borders").relative_dir == "borders/nested/");
	const auto brushes = BrushCreatorXml::ResolveSectionTarget(materials, "brushes");
	REQUIRE(brushes.relative_dir == "data/");
	// The include an earlier export wrote with a backslash counts: no second include for the same file.
	REQUIRE_FALSE(BrushCreatorXml::EnsureCreatorInclude(materials, "brushes", brushes.relative_dir));
}

TEST_CASE("items of an earlier export are found in the creator brush file", "[brush_creator]") {
	pugi::xml_document doc;
	REQUIRE(doc.load(
		R"(<materials>)"
		R"(<brush name="marsh" type="ground"><item id="300" chance="10" /><border align="outer" id="9" /></brush>)"
		R"(<brush name="fence" type="wall"><wall type="horizontal"><item id="400" chance="1" /></wall>)"
		R"(<wall type="vertical"><item id="401" chance="1" /></wall></brush>)"
		R"(<brush name="rocks" type="doodad"><item id="500" chance="1" /></brush>)"
		R"(<border id="9"><borderitem edge="n" item="600" /></border>)"
		R"(</materials>)"
	));
	const std::map<uint16_t, std::string> owners = BrushCreatorXml::ExportedBrushItems(doc.child("materials"));
	REQUIRE(owners == std::map<uint16_t, std::string> { { 300, "marsh" }, { 400, "fence" }, { 401, "fence" }, { 500, "rocks" } });
}

namespace {

	namespace fs = std::filesystem;

	// A folder of its own under the system temp folder, removed again at the end of the test.
	struct TempFolder {
		fs::path path;
		explicit TempFolder(std::string_view name) :
			path(fs::temp_directory_path() / std::format("rme_brush_creator_{}", name)) {
			std::error_code ec;
			fs::remove_all(path, ec);
			fs::create_directories(path);
		}
		~TempFolder() {
			std::error_code ec;
			fs::remove_all(path, ec);
		}
		TempFolder(const TempFolder&) = delete;
		TempFolder& operator=(const TempFolder&) = delete;
	};

	void WriteText(const fs::path& path, std::string_view text) {
		fs::create_directories(path.parent_path());
		std::ofstream out(path, std::ios::binary);
		out << text;
	}

} // namespace

TEST_CASE("a file write reports a failure instead of a half-written success", "[brush_creator]") {
	const TempFolder folder("write");
	const fs::path file = folder.path / "brush_creator.xml";

	pugi::xml_document doc;
	doc.append_child("materials").append_child("brush").append_attribute("name").set_value("marsh");
	REQUIRE(BrushCreatorFiles::SaveDocument(doc, file));
	pugi::xml_document reloaded;
	REQUIRE(reloaded.load_file(file.wstring().c_str()));
	REQUIRE(std::string(reloaded.child("materials").child("brush").attribute("name").as_string()) == "marsh");

	REQUIRE(BrushCreatorFiles::WriteBytes(file, "old bytes"));
	REQUIRE_FALSE(BrushCreatorFiles::WriteBytes(folder.path, "x")); // a folder cannot be written as a file
	REQUIRE_FALSE(BrushCreatorFiles::SaveDocument(doc, folder.path / "missing" / "x.xml"));
}

TEST_CASE("an existing tileset is found in the file that declares it", "[brush_creator]") {
	const TempFolder folder("tilesets");
	WriteText(folder.path / "palettes.xml",
		R"(<materials>)"
		R"(<palette name="Terrain"><tileset><include folder="tilesets\terrain" subfolders="true" /></tileset>)"
		R"(<tileset><include file="tilesets/roads.xml" /></tileset></palette>)"
		R"(<palette name="Doodad"><tileset><include folder="tilesets/doodad" /></tileset></palette>)"
		R"(</materials>)");
	WriteText(folder.path / "tilesets" / "terrain" / "nature.xml", R"(<tileset name="Nature Set"><brush name="grass" /></tileset>)");
	WriteText(folder.path / "tilesets" / "terrain" / "deep" / "x.xml", R"(<tileset name="Swamp" />)");
	WriteText(folder.path / "tilesets" / "roads.xml", R"(<tileset name="Roads" />)");
	WriteText(folder.path / "tilesets" / "doodad" / "trees.xml", R"(<tileset name="Trees" />)");

	const fs::path palettes = folder.path / "palettes.xml";
	const auto found = [&palettes](std::string_view palette, std::string_view tileset) {
		const std::optional<fs::path> file = BrushCreatorFiles::FindTilesetFile(palettes, palette, tileset);
		return file ? file->lexically_normal().generic_string() : std::string("-");
	};
	const auto expected = [&folder](const fs::path& relative) { return (folder.path / relative).lexically_normal().generic_string(); };
	REQUIRE(found("Terrain", "nature set") == expected("tilesets/terrain/nature.xml"));
	REQUIRE(found("terrain", "Swamp") == expected("tilesets/terrain/deep/x.xml"));
	REQUIRE(found("Terrain", "Roads") == expected("tilesets/roads.xml"));
	REQUIRE(found("Terrain", "Trees") == "-"); // another palette's tileset
	REQUIRE(found("Doodad", "Trees") == expected("tilesets/doodad/trees.xml"));
	REQUIRE(found("Terrain", "Missing") == "-");
	REQUIRE_FALSE(BrushCreatorFiles::FindTilesetFile(folder.path / "none.xml", "Terrain", "Roads").has_value());
}
