#include "brushes/brush_definition_check.h"

#include <catch2/catch_test_macros.hpp>

using BrushDefinitionCheck::BrushFacts;
using BrushDefinitionCheck::EmptyBrushWarning;

TEST_CASE("a brush that places nothing is reported once, by name and type", "[brush_definitions]") {
	const auto warning = EmptyBrushWarning(BrushFacts { "ice", "ground", 0 });
	REQUIRE(warning.has_value());
	CHECK(warning->find("brush=\"ice\"") != std::string::npos);
	CHECK(warning->find("type=ground") != std::string::npos);
	CHECK(warning->starts_with("brush_definitions:"));
}

TEST_CASE("a brush with items is fine", "[brush_definitions]") {
	CHECK_FALSE(EmptyBrushWarning(BrushFacts { "grass", "ground", 3 }).has_value());
	CHECK_FALSE(EmptyBrushWarning(BrushFacts { "mountain", "ground", 1 }).has_value()); // optional border only
}
