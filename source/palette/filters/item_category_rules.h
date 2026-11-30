//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_FILTERS_ITEM_CATEGORY_RULES_H_
#define RME_PALETTE_FILTERS_ITEM_CATEGORY_RULES_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

// Palette filter presets (issue #1150): which items a category keeps. Pure rules over plain facts,
// so they compose with the text search and are tested without item data or wx.
namespace PaletteFilters {

	enum class Category : uint8_t {
		All,
		Grounds,
		Borders,
		Walls,
		Doodads,
		TablesCarpets,
		Doors,
		Containers,
		Unassigned,
		MissingBorder,
	};

	// What an item is, read from its definition and editor data.
	struct ItemFacts {
		bool ground = false;
		bool border = false;
		bool wall = false;
		bool table = false;
		bool carpet = false;
		bool door = false; // a door item or a wall brush door piece
		bool container = false;
		bool in_doodad_brush = false; // used by a doodad brush
		bool in_brush = false; // owned by a ground, wall, table, carpet or door brush
		bool blocking = false; // unpassable, like water and mountains
		bool brush_without_border = false; // owned by a ground brush that has no border at all
	};

	[[nodiscard]] bool Matches(Category category, const ItemFacts& facts) noexcept;

	// Menu order; All first.
	[[nodiscard]] std::span<const Category> AllCategories() noexcept;
	[[nodiscard]] std::string_view Label(Category category) noexcept;
	// Stable key for the saved setting ("all", "grounds", ...), and back.
	[[nodiscard]] std::string_view Key(Category category) noexcept;
	[[nodiscard]] std::optional<Category> FromKey(std::string_view key) noexcept;

} // namespace PaletteFilters

#endif
