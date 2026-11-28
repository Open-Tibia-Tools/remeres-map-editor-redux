#include "app/client_asset_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using namespace client_asset_probe;

namespace {
	void appendRun(std::vector<uint8_t>& blob, uint16_t transparent, uint16_t colored, uint8_t bpp, uint8_t fill = 0x40) {
		blob.push_back(static_cast<uint8_t>(transparent & 0xFF));
		blob.push_back(static_cast<uint8_t>(transparent >> 8));
		blob.push_back(static_cast<uint8_t>(colored & 0xFF));
		blob.push_back(static_cast<uint8_t>(colored >> 8));
		blob.insert(blob.end(), static_cast<size_t>(colored) * bpp, fill);
	}
}

TEST_CASE("ValidateSpriteRunEncoding accepts a full 1024-pixel run list", "[client_asset_probe]") {
	std::vector<uint8_t> rgb;
	appendRun(rgb, 512, 512, 3);
	REQUIRE(ValidateSpriteRunEncoding(rgb, 3));

	std::vector<uint8_t> rgba;
	appendRun(rgba, 1000, 24, 4);
	REQUIRE(ValidateSpriteRunEncoding(rgba, 4));
}

TEST_CASE("ValidateSpriteRunEncoding accepts a run list that omits the transparent tail", "[client_asset_probe]") {
	// The decoder fills the remaining pixels with transparency, so most real sprites stop early.
	std::vector<uint8_t> rgb;
	appendRun(rgb, 10, 5, 3);
	appendRun(rgb, 20, 7, 3);
	REQUIRE(ValidateSpriteRunEncoding(rgb, 3));
	REQUIRE(ValidateSpriteRunEncoding(std::vector<uint8_t> {}, 3));
}

TEST_CASE("ValidateSpriteRunEncoding tells RGB from RGBA", "[client_asset_probe]") {
	std::vector<uint8_t> rgb;
	appendRun(rgb, 10, 5, 3);
	REQUIRE(ValidateSpriteRunEncoding(rgb, 3));
	REQUIRE_FALSE(ValidateSpriteRunEncoding(rgb, 4)); // 5 colored pixels need 20 bytes, only 15 follow

	std::vector<uint8_t> rgba;
	appendRun(rgba, 10, 5, 4, 0xFF);
	REQUIRE(ValidateSpriteRunEncoding(rgba, 4));
	REQUIRE_FALSE(ValidateSpriteRunEncoding(rgba, 3)); // the 5 leftover bytes read as a 0xFFFF-pixel run
}

TEST_CASE("ValidateSpriteRunEncoding rejects malformed run lists", "[client_asset_probe]") {
	std::vector<uint8_t> overflow;
	appendRun(overflow, 1000, 30, 3);
	REQUIRE_FALSE(ValidateSpriteRunEncoding(overflow, 3));

	std::vector<uint8_t> truncated;
	appendRun(truncated, 0, 10, 3);
	truncated.resize(truncated.size() - 1);
	REQUIRE_FALSE(ValidateSpriteRunEncoding(truncated, 3));

	// Bytes left after the runs (the decoder ignores them; the probe is stricter).
	std::vector<uint8_t> trailing;
	appendRun(trailing, 0, 1024, 3);
	trailing.push_back(0);
	REQUIRE_FALSE(ValidateSpriteRunEncoding(trailing, 3));

	const std::vector<uint8_t> partial_header { 0x01, 0x00 };
	REQUIRE_FALSE(ValidateSpriteRunEncoding(partial_header, 3));
}

TEST_CASE("DecideTransparency follows the clear majority only", "[client_asset_probe]") {
	REQUIRE(DecideTransparency({ .opaque = 64, .alpha = 0 }) == false);
	REQUIRE(DecideTransparency({ .opaque = 0, .alpha = 64 }) == true);
	REQUIRE(DecideTransparency({ .opaque = 64, .alpha = 9 }) == false);
	REQUIRE_FALSE(DecideTransparency({ .opaque = 5, .alpha = 5 }).has_value());
	REQUIRE_FALSE(DecideTransparency({}).has_value());
}

TEST_CASE("DecideExtended picks the only or clearly better index layout", "[client_asset_probe]") {
	const IndexCandidateScore invalid {};
	REQUIRE(DecideExtended(invalid, { true, 64 }) == true);
	REQUIRE(DecideExtended({ true, 64 }, invalid) == false);
	REQUIRE(DecideExtended({ true, 3 }, { true, 60 }) == true);
	REQUIRE_FALSE(DecideExtended({ true, 30 }, { true, 30 }).has_value());
	REQUIRE_FALSE(DecideExtended(invalid, invalid).has_value());
	REQUIRE_FALSE(DecideExtended({ true, 0 }, { true, 0 }).has_value());
}

TEST_CASE("SelectEvenSamples spreads samples over the whole index", "[client_asset_probe]") {
	std::vector<uint32_t> values(1000);
	for (uint32_t i = 0; i < values.size(); ++i) {
		values[i] = i;
	}
	const auto samples = SelectEvenSamples(values, 5);
	REQUIRE(samples == std::vector<uint32_t> { 0, 249, 499, 749, 999 });

	const std::vector<uint32_t> few { 7, 8, 9 };
	REQUIRE(SelectEvenSamples(few, 64) == few);
	REQUIRE(SelectEvenSamples(few, 1) == std::vector<uint32_t> { 7 });
	REQUIRE(SelectEvenSamples(few, 0).empty());
	REQUIRE(SelectEvenSamples(std::vector<uint32_t> {}, 4).empty());
}

TEST_CASE("CompareClientFlags reports only decided flags that differ", "[client_asset_probe]") {
	REQUIRE(CompareClientFlags(true, true, { .transparency = true, .extended = true }).empty());
	REQUIRE(CompareClientFlags(true, true, {}).empty());

	const auto mismatches = CompareClientFlags(true, false, { .transparency = false, .extended = true });
	REQUIRE(mismatches.size() == 2);
	REQUIRE(mismatches[0] == FlagMismatch { ClientFlag::Transparency, true, false });
	REQUIRE(mismatches[1] == FlagMismatch { ClientFlag::Extended, false, true });

	REQUIRE(CompareClientFlags(true, true, { .transparency = false, .extended = std::nullopt }).size() == 1);
}

TEST_CASE("DescribeFlagMismatch names the file, the finding and both values", "[client_asset_probe]") {
	const auto message = DescribeFlagMismatch("13.10", "Tibia.spr", { ClientFlag::Transparency, true, false });
	REQUIRE(message.starts_with("Client 13.10: Tibia.spr has RGB sprites (transparency = false), but the client is configured with transparency = true."));
	REQUIRE(message.find("Preferences > Client Version") != std::string::npos);

	const auto extended = DescribeFlagMismatch("8.60", "Tibia.spr", { ClientFlag::Extended, false, true });
	REQUIRE(extended.find("has a 32-bit sprite count (extended = true)") != std::string::npos);
}
