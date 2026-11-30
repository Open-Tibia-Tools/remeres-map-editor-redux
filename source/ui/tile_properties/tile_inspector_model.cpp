//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/tile_properties/tile_inspector_model.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <numeric>
#include <unordered_map>

namespace TileInspector {

	namespace {

		std::string_view Trim(std::string_view text) {
			const auto is_space = [](unsigned char c) { return std::isspace(c) != 0; };
			while (!text.empty() && is_space(static_cast<unsigned char>(text.front()))) {
				text.remove_prefix(1);
			}
			while (!text.empty() && is_space(static_cast<unsigned char>(text.back()))) {
				text.remove_suffix(1);
			}
			return text;
		}

		bool ContainsIgnoringCase(std::string_view text, std::string_view needle) {
			const auto lower = [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); };
			const auto found = std::search(text.begin(), text.end(), needle.begin(), needle.end(), [&lower](char a, char b) {
				return lower(a) == lower(b);
			});
			return found != text.end();
		}

	} // namespace

	std::string_view KindLabel(const ItemKindFacts& facts) noexcept {
		if (facts.container) {
			return "container";
		}
		if (facts.podium) {
			return "podium";
		}
		if (facts.depot) {
			return "depot";
		}
		if (facts.door) {
			return "door";
		}
		if (facts.teleport) {
			return "teleport";
		}
		if (facts.fluid) {
			return "fluid";
		}
		if (facts.text) {
			return "text";
		}
		if (facts.stackable) {
			return "stack";
		}
		if (facts.ground) {
			return "ground";
		}
		if (facts.border) {
			return "border";
		}
		return "item";
	}

	std::string RowSubtitle(uint32_t id, std::string_view kind) {
		if (id == 0) {
			return std::string(kind);
		}
		return std::format("id {} \xC2\xB7 {}", id, kind);
	}

	std::string CountLabel(bool stackable, uint32_t count) {
		if (!stackable || count <= 1) {
			return {};
		}
		return std::format("\xC3\x97{}", count);
	}

	bool MatchesFilter(std::string_view query, uint32_t id, std::string_view name) {
		query = Trim(query);
		if (query.empty()) {
			return true;
		}
		if (ContainsIgnoringCase(name, query)) {
			return true;
		}
		const std::string id_text = std::to_string(id);
		return std::string_view(id_text).starts_with(query);
	}

	RowAction RowActionAt(int distance_from_right, int slot_width) noexcept {
		if (slot_width <= 0 || distance_from_right < 0 || distance_from_right >= slot_width * kRowActionSlots) {
			return RowAction::None;
		}
		switch (distance_from_right / slot_width) {
			case 0:
				return RowAction::Delete;
			case 1:
				return RowAction::MoveUp;
			default:
				return RowAction::MoveDown;
		}
	}

	std::optional<int> RowActionSlot(RowAction action) noexcept {
		switch (action) {
			case RowAction::Delete:
				return 0;
			case RowAction::MoveUp:
				return 1;
			case RowAction::MoveDown:
				return 2;
			case RowAction::None:
				break;
		}
		return std::nullopt;
	}

	std::optional<std::string> ActionIdError(long value) {
		if (value == 0 || (value >= 100 && value <= 0xFFFF)) {
			return std::nullopt;
		}
		return "Action ID must be 0 or between 100 and 65535.";
	}

	std::optional<std::string> UniqueIdError(long value) {
		if (value == 0 || (value >= 1000 && value <= 0xFFFF)) {
			return std::nullopt;
		}
		return "Unique ID must be 0 or between 1000 and 65535.";
	}

	std::optional<std::string> TierError(long value) {
		if (value >= 0 && value <= 0xFF) {
			return std::nullopt;
		}
		return "Item tier must be between 0 and 255.";
	}

	bool CanAggregate(std::size_t tile_count) noexcept {
		return tile_count <= kMaxAggregateTiles;
	}

	FlagState FlagStateOf(std::size_t set_count, std::size_t total) noexcept {
		if (set_count == 0 || total == 0) {
			return FlagState::Off;
		}
		return set_count >= total ? FlagState::On : FlagState::Mixed;
	}

	std::string FlagLabel(std::string_view name, std::size_t set_count, std::size_t total, bool aggregate) {
		if (!aggregate) {
			return std::string(name);
		}
		return std::format("{} {}/{}", name, set_count, total);
	}

	std::optional<long> CommonValue(std::span<const long> values) noexcept {
		if (values.empty()) {
			return std::nullopt;
		}
		const long first = values.front();
		for (const long value : values) {
			if (value != first) {
				return std::nullopt;
			}
		}
		return first;
	}

	std::vector<std::vector<std::size_t>> GroupByKey(std::span<const uint32_t> keys) {
		std::vector<std::vector<std::size_t>> groups;
		std::unordered_map<uint32_t, std::size_t> group_of_key;
		for (std::size_t index = 0; index < keys.size(); ++index) {
			const auto [it, inserted] = group_of_key.try_emplace(keys[index], groups.size());
			if (inserted) {
				groups.emplace_back();
			}
			groups[it->second].push_back(index);
		}
		std::stable_sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) {
			return a.size() > b.size();
		});
		return groups;
	}

	std::string SelectionSummary(std::size_t tiles, std::size_t items, std::size_t kinds) {
		const auto count = [](std::size_t n, std::string_view one, std::string_view many) {
			return std::format("{} {}", n, n == 1 ? one : many);
		};
		return std::format(
			"Selection: {}, {}, {}", count(tiles, "tile", "tiles"), count(items, "item", "items"), count(kinds, "kind", "kinds")
		);
	}

	int MaxCount(const CountFacts& facts) noexcept {
		int max_count = facts.stackable ? 100 : 7;
		if (facts.charged && facts.client_charged) {
			max_count = 250;
		}
		if (facts.extra_charged) {
			max_count = 65500;
		}
		return max_count;
	}

} // namespace TileInspector
