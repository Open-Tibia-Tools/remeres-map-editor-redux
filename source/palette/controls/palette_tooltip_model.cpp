//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "palette/controls/palette_tooltip_model.h"

#include <algorithm>
#include <format>

namespace PaletteTooltip {

	namespace {

		template <typename T>
		void AppendJoined(std::string& out, std::span<const T> parts, size_t limit) {
			const size_t count = std::min(parts.size(), limit);
			for (size_t i = 0; i < count; ++i) {
				if (i > 0) {
					out += ", ";
				}
				out += std::format("{}", parts[i]);
			}
			if (parts.size() > limit) {
				out += std::format(", +{} more", parts.size() - limit);
			}
		}

	} // namespace

	std::vector<std::string_view> DescribeFlags(const ItemFlagFacts& flags) {
		std::vector<std::string_view> names;
		names.reserve(16);
		names.push_back(flags.unpassable ? "Unpassable" : "Walkable");
		names.push_back(flags.moveable ? "Moveable" : "Unmovable");
		const std::pair<bool, std::string_view> optional_flags[] = {
			{ flags.pickupable, "Pickupable" },
			{ flags.stackable, "Stackable" },
			{ flags.block_missiles, "Blocks missiles" },
			{ flags.block_pathfinder, "Blocks pathfinder" },
			{ flags.has_elevation, "Has elevation" },
			{ flags.floor_change, "Floor change" },
			{ flags.full_tile, "Full tile" },
			{ flags.readable, "Readable" },
			{ flags.writeable, "Writeable" },
			{ flags.force_use, "Force use" },
			{ flags.dist_read, "Distance read" },
			{ flags.rotatable, "Rotatable" },
			{ flags.hangable, "Hangable" },
			{ flags.hook_south, "Hook south" },
			{ flags.hook_east, "Hook east" },
		};
		for (const auto& [set, name] : optional_flags) {
			if (set) {
				names.push_back(name);
			}
		}
		return names;
	}

	std::string Build(const Facts& facts, Limits limits) {
		std::string text(facts.name);
		if (!facts.kind.empty()) {
			text += std::format("\nType: {}", facts.kind);
		}
		if (!facts.item_ids.empty()) {
			text += facts.item_ids.size() == 1 ? "\nID: " : "\nIDs: ";
			AppendJoined(text, facts.item_ids, limits.ids);
		}

		// Union of the item flags, first-seen order, so a multi-item brush lists each flag once.
		std::vector<std::string_view> flags;
		size_t decaying = 0;
		for (const ItemFlagFacts& item : facts.items) {
			for (const std::string_view name : DescribeFlags(item)) {
				if (std::ranges::find(flags, name) == flags.end()) {
					flags.push_back(name);
				}
			}
			decaying += item.decays ? 1 : 0;
		}
		if (!flags.empty()) {
			text += "\nFlags: ";
			AppendJoined(text, std::span<const std::string_view>(flags), limits.flags);
		}
		if (decaying > 0) {
			text += facts.items.size() == 1 ? std::string("\nDecays") : std::format("\nDecays: {} of {} items", decaying, facts.items.size());
		}
		return text;
	}

} // namespace PaletteTooltip
