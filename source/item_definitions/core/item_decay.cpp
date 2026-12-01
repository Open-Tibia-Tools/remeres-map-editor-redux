//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "item_definitions/core/item_decay.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <unordered_map>
#include <unordered_set>

namespace {

	bool EqualsAsciiIgnoreCase(std::string_view a, std::string_view b) noexcept {
		if (a.size() != b.size()) {
			return false;
		}
		for (size_t i = 0; i < a.size(); ++i) {
			const unsigned char ca = static_cast<unsigned char>(a[i]);
			const unsigned char cb = static_cast<unsigned char>(b[i]);
			if (std::tolower(ca) != std::tolower(cb)) {
				return false;
			}
		}
		return true;
	}

	// Whole-string unsigned decimal; strings such as "12abc" or "-1" do not count.
	bool ParseUnsigned(std::string_view text, uint32_t& out) noexcept {
		if (text.empty()) {
			return false;
		}
		uint32_t parsed = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
		if (error != std::errc {} || end != text.data() + text.size()) {
			return false;
		}
		out = parsed;
		return true;
	}

} // namespace

ItemDecayAttribute ApplyItemDecayAttribute(
	std::string_view key,
	std::string_view value,
	std::optional<ItemDecayInfo>& decay
) {
	if (value.empty()) {
		return ItemDecayAttribute::NotDecay;
	}
	if (EqualsAsciiIgnoreCase(key, "decayto")) {
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		info.configured = true;
		info.target_known = ParseUnsigned(value, info.target_id);
		return ItemDecayAttribute::Applied;
	}
	if (EqualsAsciiIgnoreCase(key, "decaytime")) {
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		info.configured = true;
		if (!info.duration_known) {
			uint32_t seconds = 0;
			if (ParseUnsigned(value, seconds)) {
				info.duration_seconds = seconds;
				info.duration_known = true;
			}
		}
		return ItemDecayAttribute::Applied;
	}
	if (EqualsAsciiIgnoreCase(key, "decay")) {
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		info.configured = true;
		return ItemDecayAttribute::Applied;
	}
	if (EqualsAsciiIgnoreCase(key, "duration")) {
		ItemDecayInfo& info = decay ? *decay : decay.emplace();
		uint32_t seconds = 0;
		if (ParseUnsigned(value, seconds)) {
			info.duration_seconds = seconds;
			info.duration_known = true;
		}
		return ItemDecayAttribute::DurationOnly;
	}
	return ItemDecayAttribute::NotDecay;
}

std::vector<ItemDecayState> ResolveItemDecayStates(std::span<const ItemDecayNode> nodes) {
	constexpr uint8_t kUnresolved = 255;

	std::unordered_map<uint32_t, size_t> index_by_id;
	index_by_id.reserve(nodes.size());
	for (size_t i = 0; i < nodes.size(); ++i) {
		// Match ItemDefinitionStore::append last-row-wins lookup when duplicate server IDs exist (e.g. resolveDatOnly remapping).
		index_by_id[nodes[i].id] = i;
	}

	std::vector<uint8_t> resolved(nodes.size(), kUnresolved);
	std::vector<ItemDecayState> states(nodes.size(), ItemDecayState::Permanent);
	std::vector<size_t> path;
	std::unordered_set<size_t> in_path;

	for (size_t root = 0; root < nodes.size(); ++root) {
		if (!nodes[root].info.configured) {
			resolved[root] = static_cast<uint8_t>(ItemDecayState::Permanent);
			continue;
		}
		if (resolved[root] != kUnresolved) {
			continue;
		}

		path.clear();
		in_path.clear();
		size_t cur = root;
		path.push_back(cur);
		in_path.insert(cur);

		ItemDecayState outcome = ItemDecayState::Permanent;
		while (true) {
			const ItemDecayInfo& info = nodes[cur].info;
			if (!info.target_known) {
				outcome = ItemDecayState::Invalid;
				break;
			}
			if (info.target_id == 0) {
				outcome = ItemDecayState::Vanishes;
				break;
			}
			const auto it = index_by_id.find(info.target_id);
			if (it == index_by_id.end()) {
				outcome = ItemDecayState::Invalid;
				break;
			}
			const size_t next_idx = it->second;
			if (!nodes[next_idx].info.configured) {
				outcome = ItemDecayState::Transforms;
				break;
			}
			if (resolved[next_idx] != kUnresolved) {
				outcome = static_cast<ItemDecayState>(resolved[next_idx]);
				break;
			}
			if (in_path.contains(next_idx)) {
				outcome = ItemDecayState::Loop;
				break;
			}
			path.push_back(next_idx);
			in_path.insert(next_idx);
			cur = next_idx;
		}

		for (const size_t idx : path) {
			resolved[idx] = static_cast<uint8_t>(outcome);
			states[idx] = outcome;
		}
	}

	return states;
}
