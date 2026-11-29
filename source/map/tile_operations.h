//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_TILE_OPERATIONS_H
#define RME_TILE_OPERATIONS_H

#include "brushes/creature/creature_placement.h"
#include "game/item.h"
#include "map/position.h"
#include <memory>
#include <vector>

class Tile;
class BaseMap;
class WallBrush;
class House;

namespace TileOperations {
	void borderize(Tile* tile, BaseMap* map);
	void cleanBorders(Tile* tile);

	void wallize(Tile* tile, BaseMap* map);
	void cleanWalls(Tile* tile);
	void cleanWalls(Tile* tile, WallBrush* wb);

	void tableize(Tile* tile, BaseMap* map);
	void cleanTables(Tile* tile);

	void carpetize(Tile* tile, BaseMap* map);

	// Moved from Tile class
	std::unique_ptr<Tile> deepCopy(const Tile* tile, BaseMap& map);
	void merge(Tile* dest, Tile* src, const BaseMap* target_map = nullptr);
	Item* transformItem(Item* old_item, uint16_t new_id, Tile* parent = nullptr);

	// A spawn arriving in the same paste or move: its centre after the operation and its radius.
	struct ArrivingSpawn {
		Position center;
		int radius = 0;
	};

	// A creature a paste or a move brings onto `tile` (not yet on the map) follows the creature
	// brush's rules (#1173): kept where the brush could place it, given a radius-1 spawn when it lies
	// outside every spawn and "Place spawn with creature" is on, otherwise removed. Spawns already on
	// the map count through the tile's location; `arriving` adds those coming with the operation.
	// Returns the rejection when the creature was removed, Allowed otherwise.
	CreaturePlacement::Result placeArrivingCreature(Tile* tile, const std::vector<ArrivingSpawn>& arriving);

	void select(Tile* tile);
	void deselect(Tile* tile);
	void selectGround(Tile* tile);
	void deselectGround(Tile* tile);
	void markSelectionChanged(Tile* tile);

	std::vector<std::unique_ptr<Item>> popSelectedItems(Tile* tile);
	// Removes exactly `item` (the ground or one stacked item) from the tile and returns it.
	// Derived tile state is recalculated. Returns nullptr when the item is not on the tile.
	std::unique_ptr<Item> removeItem(Tile* tile, const Item* item);
	ItemVector getSelectedItems(Tile* tile, bool unzoomed = false);
	Item* getTopSelectedItem(Tile* tile);

	void addBorderItem(Tile* tile, std::unique_ptr<Item> item);
	void addWallItem(Tile* tile, std::unique_ptr<Item> item);

	void addHouseExit(Tile* tile, House* h);
	void removeHouseExit(Tile* tile, House* h);

	void update(Tile* tile);
	void updateSelectionState(Tile* tile);
}

#endif
