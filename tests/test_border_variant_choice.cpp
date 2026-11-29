#include "brushes/ground/border_variant_choice.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

namespace {

	BorderVariantIdSets Sets() {
		BorderVariantIdSets sets;
		sets.default_ids = { 10, 11, 12 };
		sets.variant_ids = { { 20, 21, 30 }, { 22, 23, 30 } }; // 30 is in both variants
		for (auto& ids : sets.variant_ids) {
			NormalizeBorderIds(ids);
		}
		NormalizeBorderIds(sets.default_ids);
		return sets;
	}

} // namespace

TEST_CASE("a variant wins when its own border items are around", "[border_variant]") {
	const std::array<uint32_t, 3> observed { 20, 21, 22 };
	CHECK(ChooseBorderVariant(Sets(), observed) == std::size_t { 0 });
}

TEST_CASE("items shared with the default set or between variants score nothing", "[border_variant]") {
	const std::array<uint32_t, 4> observed { 10, 11, 30, 30 };
	CHECK_FALSE(ChooseBorderVariant(Sets(), observed).has_value());
}

TEST_CASE("a tie or no evidence keeps the default borders", "[border_variant]") {
	const std::array<uint32_t, 2> tie { 20, 22 };
	CHECK_FALSE(ChooseBorderVariant(Sets(), tie).has_value());
	CHECK_FALSE(ChooseBorderVariant(Sets(), std::span<const uint32_t> {}).has_value());
	BorderVariantIdSets no_variants;
	no_variants.default_ids = { 10 };
	const std::array<uint32_t, 1> some { 20 };
	CHECK_FALSE(ChooseBorderVariant(no_variants, some).has_value());
}

TEST_CASE("the second variant wins with more pieces around", "[border_variant]") {
	const std::array<uint32_t, 5> observed { 20, 22, 23, 23, 0 };
	CHECK(ChooseBorderVariant(Sets(), observed) == std::size_t { 1 });
}

TEST_CASE("border id sets are sorted and unique", "[border_variant]") {
	std::vector<uint32_t> ids { 5, 3, 5, 1 };
	NormalizeBorderIds(ids);
	CHECK(ids == std::vector<uint32_t> { 1, 3, 5 });
}
