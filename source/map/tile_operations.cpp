//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "map/tile_operations.h"
#include "map/tile.h"
#include "map/basemap.h"
#include "game/item.h"
#include "game/house.h"
#include "game/spawn.h"
#include "game/complexitem.h"
#include "game/creature.h"
#include "editor/editor.h"
#include "ui/gui.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/ground/ground_border_placement.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/table/table_brush.h"
#include "brushes/carpet/carpet_brush.h"
#include "item_definitions/core/item_definition_store.h"
#include <algorithm>
#include <functional>
#include <ranges>
#include <queue>

namespace TileOperations {

	namespace {

		template <typename Predicate>
		void cleanItems(Tile* tile, Predicate p) {
			auto& items = tile->items;
			auto first_to_remove = std::stable_partition(items.begin(), items.end(), std::not_fn(p));

			items.erase(first_to_remove, items.end());
		}

		void UpdateItemFlags(const Item* i, uint16_t& statflags, uint8_t& minimapColor) {
			if (i->getUniqueID() != 0) {
				statflags |= TILESTATE_UNIQUE;
			}
			if (i->getMiniMapColor() != 0) {
				minimapColor = i->getMiniMapColor();
			}

			const auto it_type = i->getDefinition();
			if (it_type.hasFlag(ItemFlag::Unpassable)) {
				statflags |= TILESTATE_BLOCKING;
			}
			if (it_type.hasFlag(ItemFlag::IsOptionalBorder)) {
				statflags |= TILESTATE_OP_BORDER;
			}
			if (it_type.hasFlag(ItemFlag::IsTable)) {
				statflags |= TILESTATE_HAS_TABLE;
			}
			if (it_type.hasFlag(ItemFlag::IsCarpet)) {
				statflags |= TILESTATE_HAS_CARPET;
			}
			if (it_type.hasFlag(ItemFlag::HookSouth)) {
				statflags |= TILESTATE_HOOK_SOUTH;
			}
			if (it_type.hasFlag(ItemFlag::HookEast)) {
				statflags |= TILESTATE_HOOK_EAST;
			}
			if (i->hasLight()) {
				statflags |= TILESTATE_HAS_LIGHT;
			}
		}

		[[nodiscard]] bool computeTileSelected(const Tile* tile) {
			return (tile->spawn && tile->spawn->isSelected()) ||
				(tile->creature && tile->creature->isSelected()) ||
				(tile->ground && tile->ground->isSelected()) ||
				std::ranges::any_of(tile->items, [](const auto& item) { return item->isSelected(); });
		}

		void applySelectionState(Tile* tile, bool isSelected) {
			if (isSelected) {
				tile->statflags |= TILESTATE_SELECTED;
			} else {
				tile->statflags &= ~TILESTATE_SELECTED;
			}
		}

	} // anonymous namespace

	void markSelectionChanged(Tile* tile) {
		if (!tile) {
			return;
		}

		if (Editor* editor = g_gui.GetCurrentEditor()) {
			editor->selection.markChanged();
		}
	}

	void CreatureArrival::noteIncomingTile(const Tile& incoming, const Position& destination, const Tile* old_destination, bool replaces_tile) {
		if (incoming.spawn) {
			arriving_spawns.push_back({ destination, incoming.spawn->getSize() });
		}
		if (old_destination && old_destination->spawn && (replaces_tile || incoming.spawn)) {
			replaced_spawns.push_back({ destination, old_destination->spawn->getSize() });
		}
	}

	bool CreatureArrival::insideSpawn(const Position& position, int map_spawn_count) const {
		const auto reaches = [&position](const SpawnReach& spawn) {
			return CreaturePlacement::WithinSpawn(position.x - spawn.center.x, position.y - spawn.center.y, position.z - spawn.center.z, spawn.radius);
		};
		if (std::ranges::any_of(arriving_spawns, reaches)) {
			return true;
		}
		// The map's spawn count still includes the spawns this operation removes or replaces.
		return map_spawn_count > std::ranges::count_if(replaced_spawns, reaches);
	}

	bool holdsOnlyCreature(const Tile& tile) {
		return tile.creature && !tile.ground && tile.items.empty() && !tile.spawn && tile.house_id == 0 && tile.getMapFlags() == 0 && !tile.hasZones() && !tile.hasInvalidZones();
	}

	std::unique_ptr<Creature> mergeIncoming(Tile* dest, Tile* src, const BaseMap* target_map) {
		std::unique_ptr<Creature> displaced;
		if (src->creature) {
			displaced = std::move(dest->creature);
		}
		merge(dest, src, target_map);
		return displaced;
	}

	ArrivalResult placeArrivingCreature(Tile* tile, CreatureArrival& arrival, std::unique_ptr<Creature> displaced) {
		if (!tile) {
			return {};
		}
		if (!tile->creature) {
			tile->creature = std::move(displaced);
			return {};
		}
		const bool is_npc = tile->creature->isNpc();
		const TileLocation* location = tile->getLocation();
		CreaturePlacement::Input input;
		input.has_creature_type = true;
		// The tile as it will be: without ground or items (void, or an empty tile the operation or an
		// earlier one left there) there is nothing to stand on.
		input.has_tile = tile->ground || !tile->items.empty();
		input.tile_blocking = tile->isBlocking();
		// A spawn on the tile itself is either arriving or kept from the destination.
		input.inside_spawn = tile->spawn || arrival.insideSpawn(tile->getPosition(), location ? location->getSpawnCount() : 0);
		input.auto_create_spawn = arrival.auto_create_spawn;
		// The tile as it will be on the map: a merge keeps the destination's protection zone, a
		// replacing tile brings its own flags.
		input.protection_zone = tile->isPZ();
		input.is_npc = is_npc;
		const Spawn::Kind kind = is_npc ? Spawn::NPCS : Spawn::MONSTERS;
		switch (CreaturePlacement::ForArrival(input)) {
			case CreaturePlacement::Arrival::Keep:
				// The tile's own spawn now holds this kind too (spawns on other tiles are not part of
				// this change, so they are left as they are).
				if (arrival.spawn_kinds && tile->spawn) {
					tile->spawn->addKind(kind);
				}
				return {};
			case CreaturePlacement::Arrival::KeepWithNewSpawn:
				tile->spawn = std::make_unique<Spawn>(1); // as the creature brush does
				if (arrival.spawn_kinds) {
					tile->spawn->addKind(kind);
				}
				// A selected creature takes its new spawn along when the selection is moved again.
				if (tile->creature->isSelected()) {
					tile->spawn->select();
				}
				// Later arrivals of the same operation lie inside it too, so they share it.
				arrival.arriving_spawns.push_back({ tile->getPosition(), 1 });
				return {};
			case CreaturePlacement::Arrival::Drop:
				break;
		}
		ArrivalResult result { CreaturePlacement::Check(input), std::move(tile->creature) };
		tile->creature = std::move(displaced);
		// The removed arrival may have been the tile's only selected content.
		updateSelectionState(tile);
		return result;
	}

	void borderize(Tile* tile, BaseMap* map) {
		GroundBrush::doBorders(map, tile);
	}

	void cleanBorders(Tile* tile) {
		if (tile->ground) {
			if (const auto base_id = rme::brushes::ground::DecideBorderGroundReset(
					true, tile->ground->isInvalidOTBMItem(), tile->ground->borderBaseGroundId())) {
				tile->ground->setID(*base_id);
			}
		}
		cleanItems(tile, [](const auto& item) { return item->isBorder(); });
		TileOperations::update(tile);
	}

	void wallize(Tile* tile, BaseMap* map) {
		WallBrush::doWalls(map, tile);
	}

	void cleanWalls(Tile* tile) {
		cleanItems(tile, [](const auto& item) { return item->isWall(); });
		TileOperations::update(tile);
	}

	void cleanWalls(Tile* tile, WallBrush* wb) {
		cleanItems(tile, [wb](const auto& item) { return item->isWall() && wb->hasWall(item.get()); });
		TileOperations::update(tile);
	}

	void tableize(Tile* tile, BaseMap* map) {
		TableBrush::doTables(map, tile);
	}

	void cleanTables(Tile* tile) {
		cleanItems(tile, [](const auto& item) { return item->isTable(); });
		TileOperations::update(tile);
	}

	void carpetize(Tile* tile, BaseMap* map) {
		CarpetBrush::doCarpets(map, tile);
	}

	// Implementation of moved methods

	std::unique_ptr<Tile> deepCopy(const Tile* tile, BaseMap& map) {
		// Use the destination map's TileLocation at the same position
		TileLocation* dest_location = map.getTileL(tile->getX(), tile->getY(), tile->getZ());
		if (!dest_location) {
			dest_location = map.createTileL(tile->getX(), tile->getY(), tile->getZ());
		}
		std::unique_ptr<Tile> copy(map.allocator.allocateTile(dest_location));
		copy->mapflags = tile->mapflags;
		copy->statflags = tile->statflags;
		copy->minimapColor = tile->minimapColor;
		copy->house_id = tile->house_id;
		if (tile->extra) {
			copy->extra = std::make_unique<TileExtraData>(*tile->extra);
		}
		if (tile->spawn) {
			copy->spawn = tile->spawn->deepCopy();
		}
		if (tile->creature) {
			copy->creature = tile->creature->deepCopy();
		}
		// Spawncount & exits are not transferred on copy!
		if (tile->ground) {
			copy->ground = tile->ground->deepCopy();
		}

		copy->items.reserve(tile->items.size());
		std::ranges::transform(tile->items, std::back_inserter(copy->items), [](const auto& item) {
			return item->deepCopy();
		});

		return copy;
	}

	void merge(Tile* dest, Tile* src, const BaseMap* target_map) {
		if (src->isPZ()) {
			dest->setPZ(true);
		}
		if (src->house_id) {
			dest->house_id = src->house_id;
		}

		if (src->ground) {
			dest->ground = std::move(src->ground);
		}

		if (src->creature) {
			dest->creature = std::move(src->creature);
		}

		if (src->spawn) {
			dest->spawn = std::move(src->spawn);
		}
		if (src->extra && (!target_map || target_map->supportsZones())) {
			for (const uint16_t zoneId : src->getZoneIds()) {
				dest->addZone(zoneId);
			}
		}
		if (src->hasInvalidZones()) {
			auto& dest_invalid_zones = dest->getOrCreateInvalidContent();
			auto& src_invalid_zones = *src->extra->invalidContent;

			dest_invalid_zones.hasStructuralMismatch = dest_invalid_zones.hasStructuralMismatch || src_invalid_zones.hasStructuralMismatch;
			dest_invalid_zones.rawMapFlags |= src_invalid_zones.rawMapFlags;
			dest_invalid_zones.unknownMapFlagBits |= src_invalid_zones.unknownMapFlagBits;

			dest->setMapFlags(dest->getMapFlags() | src_invalid_zones.unknownMapFlagBits);

			dest_invalid_zones.opaqueTileAttributes.reserve(dest_invalid_zones.opaqueTileAttributes.size() + src_invalid_zones.opaqueTileAttributes.size());
			for (auto& attribute : src_invalid_zones.opaqueTileAttributes) {
				dest_invalid_zones.opaqueTileAttributes.push_back(std::move(attribute));
			}

			dest_invalid_zones.opaqueChildNodes.reserve(dest_invalid_zones.opaqueChildNodes.size() + src_invalid_zones.opaqueChildNodes.size());
			for (auto& node : src_invalid_zones.opaqueChildNodes) {
				dest_invalid_zones.opaqueChildNodes.push_back(std::move(node));
			}
		}
		src->extra.reset();

		dest->items.reserve(dest->items.size() + src->items.size());
		for (auto& item : src->items) {
			dest->addItem(std::move(item));
		}
		src->items.clear();
		TileOperations::update(dest);
	}

	Item* transformItem(Item* old_item, uint16_t new_id, Tile* parent) {
		if (old_item == nullptr) {
			return nullptr;
		}

		const uint16_t old_id = old_item->getID();
		old_item->setID(new_id);
		// Through the magic of deepCopy, this will now be a pointer to an item of the correct type.
		std::unique_ptr<Item> new_item_ptr = old_item->deepCopy();
		Item* new_item = new_item_ptr.get();

		if (parent) {
			// Find the old item and remove it from the tile, insert this one instead!
			if (old_item == parent->ground.get()) {
				parent->ground = std::move(new_item_ptr);
				TileOperations::update(parent);
				return new_item;
			}

			std::queue<Container*> containers;
			for (auto& item_ptr : parent->items) {
				if (item_ptr.get() == old_item) {
					item_ptr = std::move(new_item_ptr);
					TileOperations::update(parent);
					return new_item;
				}

				if (Container* c = item_ptr->asContainer()) {
					containers.push(c);
				}
			}

			while (!containers.empty()) {
				Container* container = containers.front();
				containers.pop();

				for (auto& item_ptr : container->getVector()) {
					if (item_ptr.get() == old_item) {
						// Found it!
						item_ptr = std::move(new_item_ptr);
						TileOperations::update(parent);
						return new_item;
					}

					if (Container* c = item_ptr->asContainer()) {
						containers.push(c);
					}
				}
			}
		}

		// If we reached here, the item was not found in the parent or parent was null.
		// Restore the old ID to keep the object consistent.
		old_item->setID(old_id);
		return nullptr;
	}

	void select(Tile* tile) {
		if (tile->empty()) {
			return;
		}
		if (tile->ground) {
			tile->ground->select();
		}
		if (tile->spawn) {
			tile->spawn->select();
		}
		if (tile->creature) {
			tile->creature->select();
		}

		std::ranges::for_each(tile->items, [](const auto& i) {
			i->select();
		});

		tile->statflags |= TILESTATE_SELECTED;
	}

	void deselect(Tile* tile) {
		if (tile->ground) {
			tile->ground->deselect();
		}
		if (tile->spawn) {
			tile->spawn->deselect();
		}
		if (tile->creature) {
			tile->creature->deselect();
		}

		std::ranges::for_each(tile->items, [](const auto& i) {
			i->deselect();
		});

		tile->statflags &= ~TILESTATE_SELECTED;
	}

	void selectGround(Tile* tile) {
		bool selected_ = false;
		if (tile->ground) {
			tile->ground->select();
			selected_ = true;
		}

		for (const auto& i : tile->items | std::views::take_while([](const auto& item) { return item->isBorderLayer(); })) {
			i->select();
			selected_ = true;
		}

		if (selected_) {
			tile->statflags |= TILESTATE_SELECTED;
		}
	}

	void deselectGround(Tile* tile) {
		if (tile->ground) {
			tile->ground->deselect();
		}

		for (const auto& i : tile->items | std::views::take_while([](const auto& item) { return item->isBorderLayer(); })) {
			i->deselect();
		}

		TileOperations::updateSelectionState(tile);
	}

	std::vector<std::unique_ptr<Item>> popSelectedItems(Tile* tile) {
		std::vector<std::unique_ptr<Item>> pop_items;

		if (!tile->isSelected()) {
			return pop_items;
		}

		if (tile->ground && tile->ground->isSelected()) {
			pop_items.push_back(std::move(tile->ground));
		}

		auto split_point = std::stable_partition(tile->items.begin(), tile->items.end(), [](const std::unique_ptr<Item>& i) { return !i->isSelected(); });
		std::move(split_point, tile->items.end(), std::back_inserter(pop_items));
		tile->items.erase(split_point, tile->items.end());

		TileOperations::update(tile);
		return pop_items;
	}

	std::unique_ptr<Item> removeItem(Tile* tile, const Item* item) {
		if (!tile || !item) {
			return nullptr;
		}

		if (tile->ground.get() == item) {
			std::unique_ptr<Item> removed = std::move(tile->ground);
			tile->setGround(nullptr);
			return removed;
		}

		const auto it = std::ranges::find_if(tile->items, [item](const std::unique_ptr<Item>& candidate) { return candidate.get() == item; });
		if (it == tile->items.end()) {
			return nullptr;
		}

		std::unique_ptr<Item> removed = std::move(*it);
		tile->items.erase(it);
		TileOperations::update(tile);
		return removed;
	}

	ItemVector getSelectedItems(Tile* tile, bool unzoomed) {
		ItemVector selected_items;

		if (!tile->isSelected()) {
			return selected_items;
		}

		if (tile->ground && tile->ground->isSelected()) {
			selected_items.push_back(tile->ground.get());
		}

		// save performance when zoomed out
		if (!unzoomed) {
			std::ranges::for_each(tile->items, [&](const auto& item) {
				if (item->isSelected()) {
					selected_items.push_back(item.get());
				}
			});
		}

		return selected_items;
	}

	Item* getTopSelectedItem(Tile* tile) {
		auto view = std::ranges::reverse_view(tile->items);
		auto it = std::ranges::find_if(view, [](const std::unique_ptr<Item>& i) {
			return i->isSelected() && !i->isMetaItem();
		});

		if (it != view.end()) {
			return it->get();
		}

		if (tile->ground && tile->ground->isSelected() && !tile->ground->isMetaItem()) {
			return tile->ground.get();
		}
		return nullptr;
	}

	void addBorderItem(Tile* tile, std::unique_ptr<Item> item) {
		if (!item) {
			return;
		}
		ASSERT(item->isBorder());

		const bool has_ground = tile->ground != nullptr;
		const bool ground_invalid = has_ground && tile->ground->isInvalidOTBMItem();
		const uint16_t ground_id = has_ground ? tile->ground->getID() : 0;
		const uint16_t ground_base_id = (has_ground && !ground_invalid) ? tile->ground->borderBaseGroundId() : 0;
		const auto action = rme::brushes::ground::DecideBorderItemPlacement(
			has_ground,
			ground_invalid,
			ground_id,
			ground_base_id,
			item->isGroundTile(),
			item->borderBaseGroundId()
		);
		if (action == rme::brushes::ground::BorderPlacementAction::ReplaceTileGround) {
			tile->ground->setID(item->getID());
		} else {
			tile->items.insert(tile->items.begin(), std::move(item));
		}
		TileOperations::update(tile);
	}

	void addWallItem(Tile* tile, std::unique_ptr<Item> item) {
		if (!item) {
			return;
		}
		ASSERT(item->isWall());
		tile->addItem(std::move(item));
	}

	void addHouseExit(Tile* tile, House* h) {
		if (!h) {
			return;
		}
		HouseExitList* house_exits = tile->location->createHouseExits();
		house_exits->push_back(h->getID());
	}

	void removeHouseExit(Tile* tile, House* h) {
		if (!h) {
			return;
		}

		HouseExitList* house_exits = tile->location->getHouseExits();
		if (!house_exits) {
			return;
		}

		std::erase(*house_exits, h->getID());
	}

	void updateSelectionState(Tile* tile) {
		const bool wasSelected = tile->isSelected();
		const bool isSelected = computeTileSelected(tile);
		applySelectionState(tile, isSelected);

		if (wasSelected != isSelected) {
			markSelectionChanged(tile);
		}
	}

	void update(Tile* tile) {
		const bool wasSelected = tile->isSelected();
		const bool isSelected = computeTileSelected(tile);
		tile->statflags &= TILESTATE_MODIFIED;
		applySelectionState(tile, isSelected);

		tile->minimapColor = 0;

		if (tile->ground) {
			if (tile->ground->isBlocking()) {
				tile->statflags |= TILESTATE_BLOCKING;
			}
			if (tile->ground->getUniqueID() != 0) {
				tile->statflags |= TILESTATE_UNIQUE;
			}
			if (tile->ground->getMiniMapColor() != 0) {
				tile->minimapColor = tile->ground->getMiniMapColor();
			}
			if (tile->ground->hasLight()) {
				tile->statflags |= TILESTATE_HAS_LIGHT;
			}
			if (tile->ground->getDefinition().hasFlag(ItemFlag::IsOptionalBorder)) {
				tile->statflags |= TILESTATE_OP_BORDER;
			}
		}

		std::ranges::for_each(tile->items, [&](const auto& i) {
			UpdateItemFlags(i.get(), tile->statflags, tile->minimapColor);
		});

		if ((tile->statflags & TILESTATE_BLOCKING) == 0) {
			if (tile->ground == nullptr && tile->items.empty()) {
				tile->statflags |= TILESTATE_BLOCKING;
			}
		}

		if (wasSelected != isSelected) {
			markSelectionChanged(tile);
		}
	}

} // namespace TileOperations
