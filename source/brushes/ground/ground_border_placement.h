//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_BRUSHES_GROUND_BORDER_PLACEMENT_H_
#define RME_BRUSHES_GROUND_BORDER_PLACEMENT_H_

#include <cstdint>
#include <optional>

namespace rme::brushes::ground {

	/**
	 * @brief Placement action for a calculated auto-border item on a tile.
	 */
	enum class BorderPlacementAction : uint8_t {
		ReplaceTileGround,
		InsertIntoTileItems,
	};

	/**
	 * @brief Mutation action for a ground-resident border inside a <specific> block.
	 */
	enum class SpecificGroundAction : uint8_t {
		None,
		ReplaceGroundId,
		RestoreBaseAndInsertOverlay,
		RestoreBaseGround,
	};

	/**
	 * @brief Returns the base ground ID to restore before border recalculation, if any.
	 *
	 * Ground-equivalent border variants (e.g. 364 -> 101) live directly in tile->ground.
	 * Clearing borders restores the canonical base ground while preserving complex attributes.
	 */
	[[nodiscard]] constexpr std::optional<uint16_t> DecideBorderGroundReset(
		bool tile_has_ground,
		bool tile_ground_is_invalid,
		uint16_t ground_border_base_id
	) noexcept {
		if (tile_has_ground && !tile_ground_is_invalid && ground_border_base_id != 0) {
			return ground_border_base_id;
		}
		return std::nullopt;
	}

	/**
	 * @brief Decides whether a calculated border item replaces tile->ground or overlays tile->items.
	 */
	[[nodiscard]] constexpr BorderPlacementAction DecideBorderItemPlacement(
		bool tile_has_ground,
		bool tile_ground_is_invalid,
		uint16_t tile_ground_id,
		uint16_t tile_ground_base_id,
		bool border_is_ground_tile,
		uint16_t border_base_ground_id
	) noexcept {
		if (!tile_has_ground || tile_ground_is_invalid) {
			return BorderPlacementAction::InsertIntoTileItems;
		}

		if (border_is_ground_tile && border_base_ground_id != 0 &&
			(tile_ground_id == border_base_ground_id || tile_ground_base_id == border_base_ground_id)) {
			return BorderPlacementAction::ReplaceTileGround;
		}

		return BorderPlacementAction::InsertIntoTileItems;
	}

	/**
	 * @brief Decides how a matching <specific> block updates a ground-resident border variant.
	 */
	[[nodiscard]] constexpr SpecificGroundAction DecideSpecificGroundBorderAction(
		bool ground_matched,
		bool already_replaced,
		bool is_replace_target,
		bool replacement_is_ground,
		bool delete_all,
		bool keep_border,
		uint16_t ground_base_id
	) noexcept {
		if (!ground_matched) {
			return SpecificGroundAction::None;
		}
		if (!already_replaced && is_replace_target) {
			return replacement_is_ground
				? SpecificGroundAction::ReplaceGroundId
				: SpecificGroundAction::RestoreBaseAndInsertOverlay;
		}
		if ((delete_all || !keep_border) && ground_base_id != 0) {
			return SpecificGroundAction::RestoreBaseGround;
		}
		return SpecificGroundAction::None;
	}

} // namespace rme::brushes::ground

#endif // RME_BRUSHES_GROUND_BORDER_PLACEMENT_H_
