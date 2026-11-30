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
class Creature;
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

	// A spawn's centre and radius (Spawn::getSize(), the radius the map's spawn count and the creature
	// brush use for every kind of creature).
	struct SpawnReach {
		Position center;
		int radius = 0;
	};

	// What one paste or move needs to check every creature it brings (#1173): the settings it runs
	// with and how it changes the spawns, so each arrival is checked against the map as it will be.
	struct CreatureArrival {
		// "Place spawn with creature".
		bool auto_create_spawn = false;
		// The map records which kinds of creature a spawn holds (OTBM 5).
		bool spawn_kinds = false;
		// Spawns the operation brings, at their centre after the operation.
		std::vector<SpawnReach> arriving_spawns;
		// Spawns on the map the operation removes or replaces.
		std::vector<SpawnReach> replaced_spawns;

		// Records the spawns one incoming tile brings to `destination` and the spawn of
		// `old_destination` it removes: a replacing tile removes it, a merged tile replaces it only
		// when it brings a spawn of its own. Call it only for tiles the operation actually places.
		void noteIncomingTile(const Tile& incoming, const Position& destination, const Tile* old_destination, bool replaces_tile);
		// Whether `position` lies inside a spawn after the operation. `map_spawn_count` is the spawn
		// count of the position before the operation.
		[[nodiscard]] bool insideSpawn(const Position& position, int map_spawn_count) const;
	};

	// Whether the tile holds a creature and nothing else of its own (ground, items, spawn, house,
	// flags, zones). Unlike Tile::size() it ignores what its location holds, such as the spawn count.
	[[nodiscard]] bool holdsOnlyCreature(const Tile& tile);

	// Merges `src` into `dest` like merge(); when `src` brings a creature, the creature `dest` held
	// is handed back instead of destroyed, so placeArrivingCreature can restore it.
	[[nodiscard]] std::unique_ptr<Creature> mergeIncoming(Tile* dest, Tile* src, const BaseMap* target_map);

	// What became of one arriving creature: Allowed when it was kept; otherwise the rejection and the
	// creature itself, so a move can return it to the tile it came from.
	struct ArrivalResult {
		CreaturePlacement::Result result = CreaturePlacement::Result::Allowed;
		std::unique_ptr<Creature> rejected;
	};

	// A creature a paste or a move brought onto `tile` (merged or replaced, not yet on the map)
	// follows the creature brush's rules: kept where the brush could place it, given a radius-1 spawn
	// when it lies outside every spawn and "Place spawn with creature" is on (recorded in `arrival`,
	// so later arrivals share it), otherwise taken off the tile and `displaced` (the creature the
	// tile held before a merge) put back. A tile without ground or items counts as no tile. On maps
	// with spawn kinds the tile's spawn gets the creature's kind.
	ArrivalResult placeArrivingCreature(Tile* tile, CreatureArrival& arrival, std::unique_ptr<Creature> displaced);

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
