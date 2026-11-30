//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "palette/filters/item_category_rules.h"

#include <array>

namespace PaletteFilters {

	namespace {

		struct CategoryInfo {
			Category category;
			std::string_view label;
			std::string_view key;
		};

		constexpr std::array<CategoryInfo, 10> kCategories { {
			{ Category::All, "All items", "all" },
			{ Category::Grounds, "Grounds", "grounds" },
			{ Category::Borders, "Borders", "borders" },
			{ Category::Walls, "Walls", "walls" },
			{ Category::Doodads, "Doodads", "doodads" },
			{ Category::TablesCarpets, "Tables / Carpets", "tables_carpets" },
			{ Category::Doors, "Doors", "doors" },
			{ Category::Containers, "Containers", "containers" },
			{ Category::Unassigned, "Unassigned (no brush)", "unassigned" },
			{ Category::MissingBorder, "Missing Border", "missing_border" },
		} };

		constexpr std::array<Category, 10> kOrder {
			Category::All,
			Category::Grounds,
			Category::Borders,
			Category::Walls,
			Category::Doodads,
			Category::TablesCarpets,
			Category::Doors,
			Category::Containers,
			Category::Unassigned,
			Category::MissingBorder,
		};

		const CategoryInfo& Info(Category category) noexcept {
			for (const CategoryInfo& info : kCategories) {
				if (info.category == category) {
					return info;
				}
			}
			return kCategories.front();
		}

	} // namespace

	bool Matches(Category category, const ItemFacts& facts) noexcept {
		switch (category) {
			case Category::All:
				return true;
			case Category::Grounds:
				return facts.ground;
			case Category::Borders:
				return facts.border;
			case Category::Walls:
				// Door pieces of a wall brush are walls too, but the Doors preset is where they go.
				return facts.wall && !facts.door;
			case Category::Doodads:
				return facts.in_doodad_brush;
			case Category::TablesCarpets:
				return facts.table || facts.carpet;
			case Category::Doors:
				return facts.door;
			case Category::Containers:
				return facts.container;
			case Category::Unassigned:
				// Not placed by any brush: only reachable through RAW. Borders count as assigned,
				// since autoborders place them.
				return !facts.in_brush && !facts.in_doodad_brush && !facts.border;
			case Category::MissingBorder:
				// Walkable floors whose ground brush draws no border; water and mountains are left out.
				return facts.ground && !facts.blocking && facts.brush_without_border;
		}
		return false;
	}

	std::span<const Category> AllCategories() noexcept {
		return kOrder;
	}

	std::string_view Label(Category category) noexcept {
		return Info(category).label;
	}

	std::string_view Key(Category category) noexcept {
		return Info(category).key;
	}

	std::optional<Category> FromKey(std::string_view key) noexcept {
		for (const CategoryInfo& info : kCategories) {
			if (info.key == key) {
				return info.category;
			}
		}
		return std::nullopt;
	}

} // namespace PaletteFilters
