#include "item_definitions/core/item_decay.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace {

	ItemDecayNode Stays(ServerItemId id) {
		return ItemDecayNode { id, {} };
	}

	ItemDecayNode DecaysTo(ServerItemId id, ServerItemId target) {
		return ItemDecayNode { id, ItemDecayInfo { .configured = true, .target_known = true, .target_id = target } };
	}

} // namespace

TEST_CASE("items that do not decay are permanent", "[item_decay]") {
	const std::array nodes { Stays(1), Stays(2) };
	const auto states = ResolveItemDecayStates(nodes);
	REQUIRE(states.size() == 2);
	CHECK(states[0] == ItemDecayState::Permanent);
	CHECK(states[1] == ItemDecayState::Permanent);
}

TEST_CASE("a chain ending on a lasting item transforms, one ending on 0 vanishes", "[item_decay]") {
	// 10 -> 11 -> 12 (stays); 20 -> 21 -> 0
	const std::array nodes { DecaysTo(10, 11), DecaysTo(11, 12), Stays(12), DecaysTo(20, 21), DecaysTo(21, 0) };
	const auto states = ResolveItemDecayStates(nodes);
	CHECK(states[0] == ItemDecayState::Transforms);
	CHECK(states[1] == ItemDecayState::Transforms);
	CHECK(states[2] == ItemDecayState::Permanent);
	CHECK(states[3] == ItemDecayState::Vanishes);
	CHECK(states[4] == ItemDecayState::Vanishes);
}

TEST_CASE("a chain that comes back is a loop, also when it enters the loop later", "[item_decay]") {
	// 1 -> 2 -> 3 -> 2; 7 -> 7
	const std::array nodes { DecaysTo(1, 2), DecaysTo(2, 3), DecaysTo(3, 2), DecaysTo(7, 7) };
	const auto states = ResolveItemDecayStates(nodes);
	CHECK(states[0] == ItemDecayState::Loop);
	CHECK(states[1] == ItemDecayState::Loop);
	CHECK(states[2] == ItemDecayState::Loop);
	CHECK(states[3] == ItemDecayState::Loop);
}

TEST_CASE("a missing target or a decay without decayTo is invalid", "[item_decay]") {
	ItemDecayNode no_target { 5, ItemDecayInfo { .configured = true } };
	const std::array nodes { DecaysTo(4, 999), no_target, DecaysTo(6, 5) };
	const auto states = ResolveItemDecayStates(nodes);
	CHECK(states[0] == ItemDecayState::Invalid);
	CHECK(states[1] == ItemDecayState::Invalid);
	CHECK(states[2] == ItemDecayState::Invalid); // its chain runs into the invalid item
}

TEST_CASE("a duration alone does not make an item decay", "[item_decay]") {
	const std::array nodes { ItemDecayNode { 8, ItemDecayInfo { .duration_known = true, .duration_seconds = 60 } } };
	CHECK(ResolveItemDecayStates(nodes)[0] == ItemDecayState::Permanent);
}

TEST_CASE("items.xml decay attributes fill the decay info", "[item_decay]") {
	std::optional<ItemDecayInfo> decay;
	CHECK(ApplyItemDecayAttribute("name", "torch", decay) == ItemDecayAttribute::NotDecay);
	CHECK_FALSE(decay.has_value());

	CHECK(ApplyItemDecayAttribute("duration", "60", decay) == ItemDecayAttribute::DurationOnly);
	REQUIRE(decay.has_value());
	CHECK_FALSE(decay->configured);
	CHECK(decay->duration_seconds == 60);

	CHECK(ApplyItemDecayAttribute("decayto", "2051", decay) == ItemDecayAttribute::Applied);
	CHECK(decay->configured);
	CHECK(decay->target_known);
	CHECK(decay->target_id == 2051);
	CHECK(decay->duration_seconds == 60); // order of the attributes does not matter

	std::optional<ItemDecayInfo> vanish;
	CHECK(ApplyItemDecayAttribute("decayto", "0", vanish) == ItemDecayAttribute::Applied);
	CHECK(vanish->target_known);
	CHECK(vanish->target_id == 0);
}

TEST_CASE("a decayTo that is not a whole number is no target, never 0", "[item_decay]") {
	for (const char* value : { "12abc", "-1", "abc" }) {
		std::optional<ItemDecayInfo> decay;
		CHECK(ApplyItemDecayAttribute("decayto", value, decay) == ItemDecayAttribute::Applied);
		CHECK(decay->configured);
		CHECK_FALSE(decay->target_known);
	}
	std::optional<ItemDecayInfo> old_format;
	CHECK(ApplyItemDecayAttribute("decaytime", "30", old_format) == ItemDecayAttribute::Applied);
	CHECK(old_format->configured);
	CHECK_FALSE(old_format->target_known);
	std::optional<ItemDecayInfo> empty;
	CHECK(ApplyItemDecayAttribute("decayto", "", empty) == ItemDecayAttribute::NotDecay);
	CHECK_FALSE(empty.has_value());
}

TEST_CASE("a brush shows the decay state most worth flagging", "[item_decay]") {
	CHECK(WorstItemDecayState(ItemDecayState::Permanent, ItemDecayState::Transforms) == ItemDecayState::Transforms);
	CHECK(WorstItemDecayState(ItemDecayState::Vanishes, ItemDecayState::Transforms) == ItemDecayState::Vanishes);
	CHECK(WorstItemDecayState(ItemDecayState::Vanishes, ItemDecayState::Loop) == ItemDecayState::Loop);
	CHECK(WorstItemDecayState(ItemDecayState::Invalid, ItemDecayState::Loop) == ItemDecayState::Invalid);
	CHECK(ItemDecayStateLabel(ItemDecayState::Vanishes) == "vanishes");
}

TEST_CASE("a long chain is resolved once per item and keeps every outcome", "[item_decay]") {
	// 1 -> 2 -> ... -> 10000 -> 0: every item vanishes; a later root joins the chain halfway.
	constexpr ServerItemId Length = 10000;
	std::vector<ItemDecayNode> nodes;
	nodes.reserve(Length + 1);
	for (ServerItemId id = 1; id <= Length; ++id) {
		nodes.push_back(DecaysTo(id, id == Length ? 0 : id + 1));
	}
	nodes.push_back(DecaysTo(20000, Length / 2));
	const auto states = ResolveItemDecayStates(nodes);
	REQUIRE(states.size() == nodes.size());
	CHECK(std::ranges::all_of(states, [](ItemDecayState state) { return state == ItemDecayState::Vanishes; }));
}
