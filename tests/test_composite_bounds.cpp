#include <catch2/catch_test_macros.hpp>

#include "util/composite_bounds.h"

#include <array>
#include <cstdint>

TEST_CASE("ComputeOccupiedGridBounds crops sparse Tibia 7.40 mountain #919 quadrants", "[composite_bounds]")
{
	// Tibia 7.40 #919 is width=2, height=2 with spriteIds = [0, 0, 0, 4214]:
	// w=0,h=0 (0), w=1,h=0 (0), w=0,h=1 (0), w=1,h=1 (4214 at top-left x=0,y=0).
	const std::array<int, 2> cols {32, 32};
	const std::array<int, 2> rows {32, 32};
	const std::array<uint8_t, 4> occupied_919 {0, 0, 0, 1};

	const auto b919 = SpriteComposite::ComputeOccupiedGridBounds(2, 2, cols, rows, occupied_919);
	CHECK(b919.origin_x == 0);
	CHECK(b919.origin_y == 0);
	CHECK(b919.width == 32);
	CHECK(b919.height == 32);
	CHECK_FALSE(b919.IsEmpty());

	// Tibia 7.40 #877 mountain SE corner is 2x2 L-shaped [4213, 4205, 4209, 0] -> stays full 64x64.
	const std::array<uint8_t, 4> occupied_877 {1, 1, 1, 0};
	const auto b877 = SpriteComposite::ComputeOccupiedGridBounds(2, 2, cols, rows, occupied_877);
	CHECK(b877.origin_x == 0);
	CHECK(b877.origin_y == 0);
	CHECK(b877.width == 64);
	CHECK(b877.height == 64);

	// Bottom-right single sub-cell w=0,h=0 shifts origin to (32, 32) cleanly.
	const std::array<uint8_t, 4> occupied_br {1, 0, 0, 0};
	const auto b_br = SpriteComposite::ComputeOccupiedGridBounds(2, 2, cols, rows, occupied_br);
	CHECK(b_br.origin_x == 32);
	CHECK(b_br.origin_y == 32);
	CHECK(b_br.width == 32);
	CHECK(b_br.height == 32);
}

TEST_CASE("ComputeOccupiedGridBounds preserves 1x2, 2x1, 1x1, and reports empty bounds", "[composite_bounds]")
{
	// 1x2 (#873): 32x64 preserved
	const std::array<int, 1> cols_1 {32};
	const std::array<int, 2> rows_2 {32, 32};
	const std::array<uint8_t, 2> occ_1x2 {1, 1};
	const auto b_1x2 = SpriteComposite::ComputeOccupiedGridBounds(1, 2, cols_1, rows_2, occ_1x2);
	CHECK(b_1x2.origin_x == 0);
	CHECK(b_1x2.origin_y == 0);
	CHECK(b_1x2.width == 32);
	CHECK(b_1x2.height == 64);

	// 2x1 (#874): 64x32 preserved
	const std::array<int, 2> cols_2 {32, 32};
	const std::array<int, 1> rows_1 {32};
	const std::array<uint8_t, 2> occ_2x1 {1, 1};
	const auto b_2x1 = SpriteComposite::ComputeOccupiedGridBounds(2, 1, cols_2, rows_1, occ_2x1);
	CHECK(b_2x1.origin_x == 0);
	CHECK(b_2x1.origin_y == 0);
	CHECK(b_2x1.width == 64);
	CHECK(b_2x1.height == 32);

	// 1x1 border retains exact 32x32 tile bounds
	const std::array<uint8_t, 1> occ_1x1 {1};
	const auto b_1x1 = SpriteComposite::ComputeOccupiedGridBounds(1, 1, cols_1, rows_1, occ_1x1);
	CHECK(b_1x1.origin_x == 0);
	CHECK(b_1x1.origin_y == 0);
	CHECK(b_1x1.width == 32);
	CHECK(b_1x1.height == 32);

	// Empty grid returns IsEmpty()
	const std::array<uint8_t, 4> occ_empty {0, 0, 0, 0};
	const auto b_empty = SpriteComposite::ComputeOccupiedGridBounds(2, 2, cols_2, rows_2, occ_empty);
	CHECK(b_empty.IsEmpty());
	CHECK(SpriteComposite::ComputeOccupiedGridBounds(0, 2, cols_2, rows_2, occ_empty).IsEmpty());
}
