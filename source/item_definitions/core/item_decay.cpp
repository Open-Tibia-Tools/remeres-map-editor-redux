//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "item_definitions/core/item_decay.h"

#include <charconv>
#include <unordered_map>
#include <unordered_set>

namespace {

	// Whole-string unsigned decimal; "12abc" or "-1" do not count.
	bool ParseUnsigned(std::string_view text, uint32_t& out) {
		uint32_t parsed = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
		if (error != std::errc {} || end != text.data() + text.size()) {
			return false;
		}
		out = parsed;
		return true;
	}

} // namespace

ItemDecayAttribute ApplyItemDecayAttribute(std::string_view key, std::string_view value, std::optional<ItemDecayInfo>& decay) {
	if (value.empty()) {
		return ItemDecayAttribute::NotDecay;
	}
	if (key == "decayto") {
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		info.configured = true;
		info.target_known = ParseUnsigned(value, info.target_id);
		return ItemDecayAttribute::Applied;
	}
	if (key == "decaytime" || key == "decay") {
		// Old format: the item decays, but the target is not given here.
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		info.configured = true;
		return ItemDecayAttribute::Applied;
	}
	if (key == "duration") {
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		info.duration_known = ParseUnsigned(value, info.duration_seconds);
		return ItemDecayAttribute::DurationOnly;
	}
	return ItemDecayAttribute::NotDecay;
}

std::vector<ItemDecayState> ResolveItemDecayStates(std::span<const ItemDecayNode> nodes) {
	std::unordered_map<ServerItemId, size_t> index_by_id;
	index_by_id.reserve(nodes.size());
	for (size_t index = 0; index < nodes.size(); ++index) {
		index_by_id.emplace(nodes[index].id, index);
	}

	std::vector<ItemDecayState> states(nodes.size(), ItemDecayState::Permanent);
	std::unordered_set<ServerItemId> visited;
	for (size_t root = 0; root < nodes.size(); ++root) {
		if (!nodes[root].info.configured) {
			continue;
		}

		visited.clear();
		const ItemDecayNode* current = &nodes[root];
		while (true) {
			if (!visited.insert(current->id).second) {
				states[root] = ItemDecayState::Loop;
				break;
			}
			if (!current->info.configured) {
				// The chain reached an item that stays: the root turns into something lasting.
				states[root] = ItemDecayState::Transforms;
				break;
			}
			if (!current->info.target_known) {
				states[root] = ItemDecayState::Invalid;
				break;
			}
			if (current->info.target_id == 0) {
				states[root] = ItemDecayState::Vanishes;
				break;
			}
			const auto target = index_by_id.find(current->info.target_id);
			if (target == index_by_id.end()) {
				states[root] = ItemDecayState::Invalid;
				break;
			}
			current = &nodes[target->second];
		}
	}
	return states;
}

int ItemDecayStatePriority(ItemDecayState state) noexcept {
	switch (state) {
		case ItemDecayState::Invalid:
			return 4;
		case ItemDecayState::Loop:
			return 3;
		case ItemDecayState::Vanishes:
			return 2;
		case ItemDecayState::Transforms:
			return 1;
		case ItemDecayState::Permanent:
			return 0;
	}
	return 0;
}

ItemDecayState WorstItemDecayState(ItemDecayState a, ItemDecayState b) noexcept {
	return ItemDecayStatePriority(b) > ItemDecayStatePriority(a) ? b : a;
}

std::string_view ItemDecayStateLabel(ItemDecayState state) noexcept {
	switch (state) {
		case ItemDecayState::Permanent:
			return "permanent";
		case ItemDecayState::Transforms:
			return "transforms";
		case ItemDecayState::Vanishes:
			return "vanishes";
		case ItemDecayState::Loop:
			return "loop";
		case ItemDecayState::Invalid:
			return "invalid";
	}
	return "invalid";
}
