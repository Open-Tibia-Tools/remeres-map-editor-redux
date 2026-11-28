//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_TILE_PROPERTIES_TILE_INSPECTOR_MODEL_H_
#define RME_UI_TILE_PROPERTIES_TILE_INSPECTOR_MODEL_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Pure decisions of the Tile Properties inspector: row captions, the contents filter, the inline
// row actions and the value rules shared with the property dialogs. No wx, Tile or Item access;
// the panels collect the facts and apply the result.
namespace TileInspector {

	// What an item is, as far as the row caption cares. The first matching kind wins, in the
	// order of the fields.
	struct ItemKindFacts {
		bool container = false;
		bool podium = false;
		bool depot = false;
		bool door = false;
		bool teleport = false;
		bool fluid = false; // fluid container or splash
		bool text = false; // can hold text
		bool stackable = false;
		bool ground = false;
		bool border = false;
	};
	[[nodiscard]] std::string_view KindLabel(const ItemKindFacts& facts) noexcept;

	// "id 2160 · stack"; just the kind when the id is 0.
	[[nodiscard]] std::string RowSubtitle(uint32_t id, std::string_view kind);

	// "×25" for a stackable item with more than one piece, otherwise empty.
	[[nodiscard]] std::string CountLabel(bool stackable, uint32_t count);

	// A row stays visible when the trimmed query is empty, its name contains the query (ASCII
	// case-insensitive) or its id starts with the query.
	[[nodiscard]] bool MatchesFilter(std::string_view query, uint32_t id, std::string_view name);

	// Inline actions at the right end of a row, one square slot each, from the right edge:
	// delete, move up, move down.
	enum class RowAction : uint8_t { None, Delete, MoveUp, MoveDown };
	inline constexpr int kRowActionSlots = 3;
	// `distance_from_right` is how far the pointer is from the row's right edge.
	[[nodiscard]] RowAction RowActionAt(int distance_from_right, int slot_width) noexcept;
	[[nodiscard]] int RowActionSlot(RowAction action) noexcept; // 0 = rightmost, -1 for None

	// Value rules (same limits as the property dialogs). An error text when the value is not
	// allowed, nothing when it is.
	[[nodiscard]] std::optional<std::string> ActionIdError(long value);
	[[nodiscard]] std::optional<std::string> UniqueIdError(long value);
	[[nodiscard]] std::optional<std::string> TierError(long value);

	struct CountFacts {
		bool stackable = false;
		bool charged = false;
		bool client_charged = false;
		bool extra_charged = false;
	};
	// Highest count/charges value the Count field accepts.
	[[nodiscard]] int MaxCount(const CountFacts& facts) noexcept;

} // namespace TileInspector

#endif
