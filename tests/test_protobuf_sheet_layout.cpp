#include "rendering/core/protobuf_sheet_layout.h"

#include <catch2/catch_test_macros.hpp>

using namespace protobuf_sheet;

TEST_CASE("SpriteSizeForType covers the CipSoft and extended layouts", "[protobuf_sheet_layout]") {
	REQUIRE(SpriteSizeForType(0) == SpriteSize { 32, 32 });
	REQUIRE(SpriteSizeForType(1) == SpriteSize { 32, 64 });
	REQUIRE(SpriteSizeForType(2) == SpriteSize { 64, 32 });
	REQUIRE(SpriteSizeForType(3) == SpriteSize { 64, 64 });
	REQUIRE(SpriteSizeForType(4) == SpriteSize { 32, 96 });
	REQUIRE(SpriteSizeForType(14) == SpriteSize { 96, 96 });
	REQUIRE(SpriteSizeForType(21) == SpriteSize { 128, 128 });
	REQUIRE(SpriteSizeForType(28) == SpriteSize { 192, 192 });
	REQUIRE(SpriteSizeForType(35) == SpriteSize { 384, 384 });
	REQUIRE(SpriteSizeForType(36) == SpriteSize { 256, 256 });
	REQUIRE(SpriteSizeForType(37) == SpriteSize { 160, 160 });
	REQUIRE(SpriteSizeForType(38) == SpriteSize { 320, 320 });
}

TEST_CASE("SpriteSizeForType rejects types no client defines", "[protobuf_sheet_layout]") {
	REQUIRE_FALSE(SpriteSizeForType(-1).has_value());
	REQUIRE_FALSE(SpriteSizeForType(39).has_value());
	REQUIRE_FALSE(SpriteSizeForType(1000).has_value());
}

TEST_CASE("Every layout fits a sheet and is a whole number of atlas cells", "[protobuf_sheet_layout]") {
	for (const SpriteSize size : kSpriteSizes) {
		REQUIRE(size.width % 32 == 0);
		REQUIRE(size.height % 32 == 0);
		REQUIRE(size.width <= kSheetDimension);
		REQUIRE(size.height <= kSheetDimension);
		REQUIRE(SpritesPerSheet(size) >= 1);
	}
}

TEST_CASE("SpritesPerSheet counts whole sprites only", "[protobuf_sheet_layout]") {
	REQUIRE(SpritesPerSheet({ 32, 32 }) == 144);
	REQUIRE(SpritesPerSheet({ 64, 64 }) == 36);
	REQUIRE(SpritesPerSheet({ 128, 128 }) == 9);
	REQUIRE(SpritesPerSheet({ 384, 384 }) == 1);
	REQUIRE(SpritesPerSheet({ 256, 256 }) == 1);
	REQUIRE(SpritesPerSheet({ 160, 160 }) == 4);
	REQUIRE(SpritesPerSheet({ 320, 320 }) == 1);
	REQUIRE(SpritesPerSheet({ 32, 96 }) == 48);
	REQUIRE(SpritesPerSheet({ 0, 32 }) == 0);
}

TEST_CASE("CellForOffset fills the sheet row by row from the top-left", "[protobuf_sheet_layout]") {
	REQUIRE(CellForOffset({ 32, 32 }, 0) == SheetCell { 0, 0 });
	REQUIRE(CellForOffset({ 32, 32 }, 11) == SheetCell { 11, 0 });
	REQUIRE(CellForOffset({ 32, 32 }, 12) == SheetCell { 0, 1 });
	REQUIRE(CellForOffset({ 32, 32 }, 143) == SheetCell { 11, 11 });
	REQUIRE(CellForOffset({ 128, 128 }, 4) == SheetCell { 1, 1 });
	REQUIRE(CellForOffset({ 160, 160 }, 3) == SheetCell { 1, 1 });
	REQUIRE(CellForOffset({ 32, 96 }, 13) == SheetCell { 1, 1 });
	REQUIRE(CellForOffset({ 96, 32 }, 4) == SheetCell { 0, 1 });
	REQUIRE(CellForOffset({ 384, 384 }, 0) == SheetCell { 0, 0 });
}

TEST_CASE("CellForOffset rejects offsets outside the sheet", "[protobuf_sheet_layout]") {
	REQUIRE_FALSE(CellForOffset({ 32, 32 }, 144).has_value());
	REQUIRE_FALSE(CellForOffset({ 160, 160 }, 4).has_value());
	REQUIRE_FALSE(CellForOffset({ 384, 384 }, 1).has_value());
	REQUIRE_FALSE(CellForOffset({ 0, 0 }, 0).has_value());
	REQUIRE_FALSE(CellForOffset({ 768, 32 }, 0).has_value());
}

TEST_CASE("SpriteCullingMarginPixels grows only for sprites larger than the base margin", "[protobuf_sheet_layout]") {
	REQUIRE(SpriteCullingMarginPixels(192, 32) == 192);
	REQUIRE(SpriteCullingMarginPixels(192, 64) == 192);
	REQUIRE(SpriteCullingMarginPixels(192, 192) == 192);
	REQUIRE(SpriteCullingMarginPixels(192, 256) == 256);
	REQUIRE(SpriteCullingMarginPixels(192, 384) == 384);
}
