#include "item_definitions/formats/dat/draw_offset.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

TEST_CASE("ResolveProtobufShift keeps positive shifts", "[draw_offset]") {
	REQUIRE(ResolveProtobufShift(0) == DrawOffsetResult { 0, false });
	REQUIRE(ResolveProtobufShift(14) == DrawOffsetResult { 14, false });
	REQUIRE(ResolveProtobufShift(32767) == DrawOffsetResult { 32767, false });
}

TEST_CASE("ResolveProtobufShift reads negative shifts written as two's complement", "[draw_offset]") {
	REQUIRE(ResolveProtobufShift(4294967282u) == DrawOffsetResult { -14, false });
	REQUIRE(ResolveProtobufShift(4294967279u) == DrawOffsetResult { -17, false });
	REQUIRE(ResolveProtobufShift(0xFFFFFFFFu) == DrawOffsetResult { -1, false });
	REQUIRE(ResolveProtobufShift(4294934528u) == DrawOffsetResult { -32768, false });
}

TEST_CASE("ResolveProtobufShift rejects shifts outside int16 instead of saturating", "[draw_offset]") {
	REQUIRE(ResolveProtobufShift(32768) == DrawOffsetResult { 0, true });
	REQUIRE(ResolveProtobufShift(65535) == DrawOffsetResult { 0, true });
	REQUIRE(ResolveProtobufShift(4294934527u) == DrawOffsetResult { 0, true });
	REQUIRE(ResolveProtobufShift(0x80000000u) == DrawOffsetResult { 0, true });
}

TEST_CASE("ResolveDrawOffset accepts exactly the int16 range", "[draw_offset]") {
	REQUIRE(ResolveDrawOffset(-32768) == DrawOffsetResult { -32768, false });
	REQUIRE(ResolveDrawOffset(-32769) == DrawOffsetResult { 0, true });
	REQUIRE(ResolveDrawOffset(INT64_MIN) == DrawOffsetResult { 0, true });
	REQUIRE(ResolveDrawOffset(INT64_MAX) == DrawOffsetResult { 0, true });
}

TEST_CASE("ResolveDrawOffset guards DAT u16 displacements", "[draw_offset]") {
	REQUIRE(ResolveDrawOffset(uint16_t { 8 }) == DrawOffsetResult { 8, false });
	REQUIRE(ResolveDrawOffset(uint16_t { 32767 }) == DrawOffsetResult { 32767, false });
	REQUIRE(ResolveDrawOffset(uint16_t { 32768 }) == DrawOffsetResult { 0, true });
	REQUIRE(ResolveDrawOffset(uint16_t { 65535 }) == DrawOffsetResult { 0, true });
}
