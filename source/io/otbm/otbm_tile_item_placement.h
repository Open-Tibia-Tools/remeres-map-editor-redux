//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_IO_OTBM_TILE_ITEM_PLACEMENT_H_
#define RME_IO_OTBM_TILE_ITEM_PLACEMENT_H_

#include <cstdint>

namespace rme::io::otbm {

	/**
	 * @brief Identifies where an item was decoded inside an OTBM tile node.
	 */
	enum class OtbmItemSlot : uint8_t {
		TileAttribute,
		ChildNode,
	};

	/**
	 * @brief Placement action for a decoded OTBM tile item.
	 */
	enum class OtbmTileItemAction : uint8_t {
		PlaceAsGround,
		InsertIntoTileItems,
	};

	/**
	 * @brief Decides how a deserialized OTBM item should be placed onto a tile.
	 *
	 * Ground-equivalent borders (e.g. 364) live directly in tile->ground, prevents
	 * unrelated child OTBM_ITEM nodes from overwriting existing ground or promoting
	 * standalone void borders, and heals legacy duplicate (base + border) tiles.
	 */
	[[nodiscard]] constexpr OtbmTileItemAction DecideOtbmTileItemPlacement(
		OtbmItemSlot slot,
		bool tile_has_ground,
		bool tile_has_items,
		bool tile_ground_is_complex,
		bool tile_ground_is_invalid,
		uint16_t tile_ground_id,
		uint16_t tile_ground_base_id,
		bool is_ground_tile,
		bool is_border,
		uint16_t border_base_ground_id
	) noexcept {
		if (slot == OtbmItemSlot::TileAttribute) {
			return is_ground_tile
				? OtbmTileItemAction::PlaceAsGround
				: OtbmTileItemAction::InsertIntoTileItems;
		}

		if (!is_ground_tile) {
			return OtbmTileItemAction::InsertIntoTileItems;
		}

		if (!tile_has_ground && !tile_has_items) {
			return (!is_border || border_base_ground_id != 0)
				? OtbmTileItemAction::PlaceAsGround
				: OtbmTileItemAction::InsertIntoTileItems;
		}

		// Heal legacy OTBM maps saved with base+border duplicates or multiple equivalent-border children.
		if (tile_has_ground && !tile_ground_is_complex && !tile_ground_is_invalid &&
			is_border && border_base_ground_id != 0 &&
			(border_base_ground_id == tile_ground_id || border_base_ground_id == tile_ground_base_id)) {
			return OtbmTileItemAction::PlaceAsGround;
		}

		return OtbmTileItemAction::InsertIntoTileItems;
	}

} // namespace rme::io::otbm

#endif // RME_IO_OTBM_TILE_ITEM_PLACEMENT_H_
