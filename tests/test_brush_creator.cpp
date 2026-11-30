#include "brushes/creator/brush_creator_model.h"
#include "io/brush_creator_xml.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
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

	REQUIRE(AllPools().size() == 2);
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
	REQUIRE(NextBorderId(borders) == 8);
	REQUIRE(NextBorderId({}) == 1);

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
