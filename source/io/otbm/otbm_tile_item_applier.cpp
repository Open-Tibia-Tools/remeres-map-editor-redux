//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "io/otbm/otbm_tile_item_applier.h"

#include "game/item.h"
#include "map/tile.h"

namespace rme::io::otbm {

	void ApplyOtbmTileItemPlacement(Tile& tile, OtbmItemSlot slot, std::unique_ptr<Item> item) {
		if (!item) {
			return;
		}

		const bool has_ground = tile.hasGround();
		const bool ground_invalid = has_ground && tile.ground->isInvalidOTBMItem();
		const OtbmTileItemAction action = DecideOtbmTileItemPlacement(
			slot,
			has_ground,
			!tile.items.empty(),
			has_ground && tile.ground->isComplex(),
			ground_invalid,
			has_ground ? tile.ground->getID() : 0,
			(has_ground && !ground_invalid) ? tile.ground->borderBaseGroundId() : 0,
			item->isGroundTile(),
			item->isBorder(),
			item->borderBaseGroundId()
		);

		switch (action) {
			case OtbmTileItemAction::PlaceAsGround:
				tile.setGroundFast(std::move(item));
				return;
			case OtbmTileItemAction::InsertIntoTileItems:
				tile.addChildItemFast(std::move(item));
				return;
		}
	}

} // namespace rme::io::otbm
