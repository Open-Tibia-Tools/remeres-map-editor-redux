#include "editor/operations/erased_ground_context.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <utility>
#include <vector>

namespace {

	struct FakeBrush {
		int id = 0;
	};

	using Erased = std::map<std::pair<int, int>, const FakeBrush*>;

	std::vector<int> IdsAround(int x, int y, const Erased& erased) {
		const auto context = ErasedGroundContext::Around<FakeBrush>(x, y, [&erased](int at_x, int at_y) -> const FakeBrush* {
			const auto it = erased.find({ at_x, at_y });
			return it == erased.end() ? nullptr : it->second;
		});
		std::vector<int> ids;
		for (const FakeBrush* brush : context.Span()) {
			ids.push_back(brush->id);
		}
		return ids;
	}

} // namespace

TEST_CASE("a floor-below erase counts the brushes erased on the tile and its neighbours", "[floor_below]") {
	const FakeBrush grass { 1 };
	const FakeBrush sand { 2 };
	const FakeBrush dirt { 3 };

	SECTION("the erased tile itself") {
		REQUIRE(IdsAround(10, 10, { { { 10, 10 }, &grass } }) == std::vector<int> { 1 });
	}

	SECTION("each of the 8 neighbours") {
		for (int dy = -1; dy <= 1; ++dy) {
			for (int dx = -1; dx <= 1; ++dx) {
				REQUIRE(IdsAround(10, 10, { { { 10 + dx, 10 + dy }, &sand } }) == std::vector<int> { 2 });
			}
		}
	}

	SECTION("tiles two steps away do not count") {
		const Erased far {
			{ { 8, 10 }, &grass },
			{ { 12, 10 }, &grass },
			{ { 10, 8 }, &grass },
			{ { 10, 12 }, &grass },
			{ { 12, 12 }, &grass },
		};
		REQUIRE(IdsAround(10, 10, far).empty());
	}

	SECTION("a brush erased on several tiles is listed once, in neighbourhood order") {
		const Erased erased {
			{ { 9, 9 }, &sand },
			{ { 10, 9 }, &grass },
			{ { 11, 9 }, &sand },
			{ { 10, 10 }, &grass },
			{ { 11, 11 }, &dirt },
		};
		REQUIRE(IdsAround(10, 10, erased) == std::vector<int> { 2, 1, 3 });
	}

	SECTION("nothing erased around") {
		REQUIRE(IdsAround(10, 10, {}).empty());
	}

	SECTION("all 9 tiles with different brushes fill the block") {
		std::vector<FakeBrush> brushes;
		for (int i = 0; i < 9; ++i) {
			brushes.push_back({ i + 1 });
		}
		Erased erased;
		int index = 0;
		for (int dy = -1; dy <= 1; ++dy) {
			for (int dx = -1; dx <= 1; ++dx) {
				erased[{ 10 + dx, 10 + dy }] = &brushes[index++];
			}
		}
		REQUIRE(IdsAround(10, 10, erased) == std::vector<int> { 1, 2, 3, 4, 5, 6, 7, 8, 9 });
	}
}
