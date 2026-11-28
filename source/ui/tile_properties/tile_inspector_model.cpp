//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/tile_properties/tile_inspector_model.h"

#include <algorithm>
#include <cctype>
#include <format>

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

	int RowActionSlot(RowAction action) noexcept {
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
		return -1;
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
