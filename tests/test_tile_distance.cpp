#include "map/tile_distance.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>

TEST_CASE("the same tile measures zero", "[ruler]") {
	const TileDistance distance = MeasureTiles(Position(100, 200, 7), Position(100, 200, 7));
	CHECK(distance.dx == 0);
	CHECK(distance.dy == 0);
	CHECK(distance.dz == 0);
	CHECK(distance.width == 1);
	CHECK(distance.height == 1);
	CHECK(distance.chebyshev == 0);
	CHECK(distance.manhattan == 0);
	CHECK(distance.euclid == 0.0);
}

TEST_CASE("a 3-4 diagonal gives Chebyshev 4, Manhattan 7 and Euclid 5", "[ruler]") {
	const TileDistance distance = MeasureTiles(Position(10, 10, 7), Position(13, 14, 7));
	CHECK(distance.dx == 3);
	CHECK(distance.dy == 4);
	CHECK(distance.width == 4);
	CHECK(distance.height == 5);
	CHECK(distance.chebyshev == 4);
	CHECK(distance.manhattan == 7);
	CHECK(distance.euclid == Catch::Approx(5.0));
}

TEST_CASE("measuring backwards flips the signs but not the sizes", "[ruler]") {
	const TileDistance forward = MeasureTiles(Position(10, 10, 7), Position(13, 14, 6));
	const TileDistance backward = MeasureTiles(Position(13, 14, 6), Position(10, 10, 7));
	CHECK(backward.dx == -forward.dx);
	CHECK(backward.dy == -forward.dy);
	CHECK(backward.dz == -forward.dz);
	CHECK(forward.dz == -1);
	CHECK(backward.width == forward.width);
	CHECK(backward.height == forward.height);
	CHECK(backward.chebyshev == forward.chebyshev);
	CHECK(backward.manhattan == forward.manhattan);
	CHECK(backward.euclid == Catch::Approx(forward.euclid));
}

TEST_CASE("adjacent tiles", "[ruler]") {
	CHECK(MeasureTiles(Position(5, 5, 7), Position(6, 5, 7)).chebyshev == 1);
	CHECK(MeasureTiles(Position(5, 5, 7), Position(6, 6, 7)).chebyshev == 1);
	CHECK(MeasureTiles(Position(5, 5, 7), Position(6, 6, 7)).manhattan == 2);
	CHECK(MeasureTiles(Position(5, 5, 7), Position(6, 6, 7)).width == 2);
}

TEST_CASE("the ruler label shows dz only across floors", "[ruler]") {
	std::array<char, 128> buffer {};
	CHECK(FormatRulerLabel(MeasureTiles(Position(10, 10, 7), Position(13, 6, 7)), buffer) == "dx 3  dy -4  |  4 x 5 tiles  |  5.00");
	CHECK(FormatRulerLabel(MeasureTiles(Position(10, 10, 7), Position(10, 12, 5)), buffer) == "dx 0  dy 2  dz -2  |  1 x 3 tiles  |  2.00");
}

TEST_CASE("the ruler label is cut to the buffer", "[ruler]") {
	std::array<char, 8> small {};
	const std::string_view label = FormatRulerLabel(MeasureTiles(Position(0, 0, 7), Position(30, 40, 7)), small);
	CHECK(label == "dx 30  d");
	CHECK(FormatRulerLabel(MeasureTiles(Position(0, 0, 7), Position(1, 1, 7)), std::span<char> {}).empty());
}
