#include "item_definitions/core/item_decay.h"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <vector>

TEST_CASE("ApplyItemDecayAttribute parses decayTo, decaytime, decay, and duration cleanly", "[item_decay]") {
	std::optional<ItemDecayInfo> info;

	CHECK(ApplyItemDecayAttribute("name", "torch", info) == ItemDecayAttribute::NotDecay);
	CHECK_FALSE(info.has_value());

	// Empty value never counts as decaying.
	CHECK(ApplyItemDecayAttribute("decayTo", "", info) == ItemDecayAttribute::NotDecay);
	CHECK_FALSE(info.has_value());

	// Duration alone leaves configured == false.
	CHECK(ApplyItemDecayAttribute("duration", "120", info) == ItemDecayAttribute::DurationOnly);
	REQUIRE(info.has_value());
	CHECK_FALSE(info->configured);
	CHECK(info->duration_known);
	CHECK(info->duration_seconds == 120);

	// Case-insensitive decayTo sets configured + target_id (including 0).
	CHECK(ApplyItemDecayAttribute("decayTo", "0", info) == ItemDecayAttribute::Applied);
	CHECK(info->configured);
	CHECK(info->target_known);
	CHECK(info->target_id == 0);

	// Invalid decayTo string sets target_known = false (never silently 0).
	std::optional<ItemDecayInfo> broken;
	CHECK(ApplyItemDecayAttribute("decayto", "12abc", broken) == ItemDecayAttribute::Applied);
	REQUIRE(broken.has_value());
	CHECK(broken->configured);
	CHECK_FALSE(broken->target_known);

	// Negative decayTo string sets target_known = false.
	std::optional<ItemDecayInfo> neg;
	CHECK(ApplyItemDecayAttribute("decayTo", "-1", neg) == ItemDecayAttribute::Applied);
	REQUIRE(neg.has_value());
	CHECK(neg->configured);
	CHECK_FALSE(neg->target_known);

	// Legacy decaytime sets configured and fills duration when duration was absent.
	std::optional<ItemDecayInfo> legacy;
	CHECK(ApplyItemDecayAttribute("decaytime", "60", legacy) == ItemDecayAttribute::Applied);
	REQUIRE(legacy.has_value());
	CHECK(legacy->configured);
	CHECK_FALSE(legacy->target_known);
	CHECK(legacy->duration_known);
	CHECK(legacy->duration_seconds == 60);

	// Re-applying decaytime when duration was already set keeps the original duration.
	std::optional<ItemDecayInfo> merged;
	CHECK(ApplyItemDecayAttribute("decayTo", "2782", merged) == ItemDecayAttribute::Applied);
	CHECK(ApplyItemDecayAttribute("duration", "240", merged) == ItemDecayAttribute::DurationOnly);
	CHECK(ApplyItemDecayAttribute("decaytime", "120", merged) == ItemDecayAttribute::Applied);
	REQUIRE(merged.has_value());
	CHECK(merged->target_id == 2782);
	CHECK(merged->duration_seconds == 240);
}

TEST_CASE("ResolveItemDecayStates resolves chains, vanishes, loops, and broken targets in linear pass", "[item_decay]") {
	const std::vector<ItemDecayNode> nodes = {
		// 100: permanent item
		ItemDecayNode { .id = 100, .info = {} },
		// 200 -> 201 -> 100 (transforms onto permanent 100)
		ItemDecayNode { .id = 200, .info = { .configured = true, .target_known = true, .target_id = 201 } },
		ItemDecayNode { .id = 201, .info = { .configured = true, .target_known = true, .target_id = 100 } },
		// 300 -> 301 -> 0 (vanishes)
		ItemDecayNode { .id = 300, .info = { .configured = true, .target_known = true, .target_id = 301 } },
		ItemDecayNode { .id = 301, .info = { .configured = true, .target_known = true, .target_id = 0 } },
		// 400 -> 401 -> 402 -> 401 (enters loop and propagates Loop back to 400)
		ItemDecayNode { .id = 400, .info = { .configured = true, .target_known = true, .target_id = 401 } },
		ItemDecayNode { .id = 401, .info = { .configured = true, .target_known = true, .target_id = 402 } },
		ItemDecayNode { .id = 402, .info = { .configured = true, .target_known = true, .target_id = 401 } },
		// 500 -> 9999 (missing target -> Invalid)
		ItemDecayNode { .id = 500, .info = { .configured = true, .target_known = true, .target_id = 9999 } },
		// 600: configured via decay without decayTo -> Invalid
		ItemDecayNode { .id = 600, .info = { .configured = true, .target_known = false } },
	};

	const std::vector<ItemDecayState> states = ResolveItemDecayStates(nodes);
	REQUIRE(states.size() == nodes.size());
	CHECK(states[0] == ItemDecayState::Permanent);
	CHECK(states[1] == ItemDecayState::Transforms);
	CHECK(states[2] == ItemDecayState::Transforms);
	CHECK(states[3] == ItemDecayState::Vanishes);
	CHECK(states[4] == ItemDecayState::Vanishes);
	CHECK(states[5] == ItemDecayState::Loop);
	CHECK(states[6] == ItemDecayState::Loop);
	CHECK(states[7] == ItemDecayState::Loop);
	CHECK(states[8] == ItemDecayState::Invalid);
	CHECK(states[9] == ItemDecayState::Invalid);
}

TEST_CASE("ResolveItemDecayStates resolves duplicate server IDs using last row consistently", "[item_decay]") {
	const std::vector<ItemDecayNode> nodes = {
		// Shadowed earlier row for 200 is permanent; canonical last row for 200 vanishes.
		ItemDecayNode { .id = 200, .info = {} },
		ItemDecayNode { .id = 100, .info = { .configured = true, .target_known = true, .target_id = 200 } },
		ItemDecayNode { .id = 200, .info = { .configured = true, .target_known = true, .target_id = 0 } },
		// Shadowed earlier row for 300 vanishes; canonical last row for 300 is permanent.
		ItemDecayNode { .id = 300, .info = { .configured = true, .target_known = true, .target_id = 0 } },
		ItemDecayNode { .id = 101, .info = { .configured = true, .target_known = true, .target_id = 300 } },
		ItemDecayNode { .id = 300, .info = {} },
	};

	const std::vector<ItemDecayState> states = ResolveItemDecayStates(nodes);
	REQUIRE(states.size() == nodes.size());
	CHECK(states[1] == ItemDecayState::Vanishes);
	CHECK(states[2] == ItemDecayState::Vanishes);
	CHECK(states[4] == ItemDecayState::Transforms);
	CHECK(states[5] == ItemDecayState::Permanent);
}
