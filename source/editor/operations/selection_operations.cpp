//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"

#include "editor/operations/selection_operations.h"
#include "editor/editor.h"
#include "editor/action.h"
#include "editor/action_queue.h"
#include "editor/selection.h"
#include "map/map.h"
#include "map/tile_operations.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/door/door_brush.h"
#include "game/creature.h"
#include "game/item.h"
#include "app/settings.h"
#include "ui/gui.h"

#include "brushes/doodad/doodad_brush.h"
#include "brushes/creature/creature_left_out.h"

#include <algorithm>
#include <optional>


namespace {

	bool RotateSelectedTileContents(Tile& tile, bool clockwise, bool toggle_doors) {
		bool changed = false;

		if (tile.ground && tile.ground->isSelected() && tile.ground->isRoteable()) {
			const ServerItemId old_id = tile.ground->getID();
			if (clockwise) {
				tile.ground->doRotate();
			} else {
				tile.ground->doRotateBackwards();
			}
			if (tile.ground->getID() != old_id) {
				changed = true;
			}
		}

		for (const auto& item : tile.items) {
			if (!item || !item->isSelected()) {
				continue;
			}

			const ServerItemId old_id = item->getID();
			if (item->isBrushDoor()) {
				if (toggle_doors) {
					DoorBrush::switchDoor(item.get());
				}
			} else if (item->isRoteable()) {
				if (clockwise) {
					item->doRotate();
				} else {
					item->doRotateBackwards();
				}
			}

			if (item->getID() != old_id) {
				changed = true;
			}
		}

		if (tile.creature && tile.creature->isSelected()) {
			const Direction old_direction = tile.creature->getDirection();
			const Direction new_direction = static_cast<Direction>((static_cast<int>(old_direction) + (clockwise ? 1 : 3)) % 4);
			if (new_direction != old_direction) {
				tile.creature->setDirection(new_direction);
				changed = true;
			}
		}

		return changed;
	}

}

void SelectionOperations::doSurroundingBorders(DoodadBrush* doodad_brush, PositionList& tilestoborder, Tile* buffer_tile, Tile* new_tile) {
	if (doodad_brush->doNewBorders() && g_settings.getInteger(Config::USE_AUTOMAGIC)) {
		tilestoborder.push_back(Position(new_tile->getPosition().x, new_tile->getPosition().y, new_tile->getPosition().z));
		if (buffer_tile->hasGround()) {
			for (int y = -1; y <= 1; y++) {
				for (int x = -1; x <= 1; x++) {
					tilestoborder.push_back(Position(new_tile->getPosition().x + x, new_tile->getPosition().y + y, new_tile->getPosition().z));
				}
			}
		} else if (buffer_tile->hasWall()) {
			tilestoborder.push_back(Position(new_tile->getPosition().x, new_tile->getPosition().y - 1, new_tile->getPosition().z));
			tilestoborder.push_back(Position(new_tile->getPosition().x - 1, new_tile->getPosition().y, new_tile->getPosition().z));
			tilestoborder.push_back(Position(new_tile->getPosition().x + 1, new_tile->getPosition().y, new_tile->getPosition().z));
			tilestoborder.push_back(Position(new_tile->getPosition().x, new_tile->getPosition().y + 1, new_tile->getPosition().z));
		}
	}
}

void SelectionOperations::removeDuplicateWalls(Tile* buffer, Tile* tile) {
	for (const auto& item : buffer->items) {
		if (item->getWallBrush()) {
			TileOperations::cleanWalls(tile, item->getWallBrush());
		}
	}
}

void SelectionOperations::borderizeSelection(Editor& editor) {
	if (editor.selection.empty()) {
		g_gui.SetStatusText("No items selected. Can't borderize.");
	}

	std::unique_ptr<Action> action = editor.actionQueue->createAction(ACTION_BORDERIZE);
	for (Tile* tile : editor.selection) {
		std::unique_ptr<Tile> newTile = TileOperations::deepCopy(tile, editor.map);
		TileOperations::borderize(newTile.get(), &editor.map);
		TileOperations::select(newTile.get());
		action->addChange(std::make_unique<Change>(std::move(newTile)));
	}
	editor.addAction(std::move(action));
}

void SelectionOperations::randomizeSelection(Editor& editor) {
	if (editor.selection.empty()) {
		g_gui.SetStatusText("No items selected. Can't randomize.");
	}

	std::unique_ptr<Action> action = editor.actionQueue->createAction(ACTION_RANDOMIZE);
	for (Tile* tile : editor.selection) {
		std::unique_ptr<Tile> newTile = TileOperations::deepCopy(tile, editor.map);
		if (newTile->ground && newTile->ground->borderBaseGroundId() != 0) {
			continue;
		}
		GroundBrush* groundBrush = newTile->getGroundBrush();
		if (groundBrush && groundBrush->isReRandomizable()) {
			groundBrush->draw(&editor.map, newTile.get(), nullptr);

			Item* oldGround = tile->ground.get();
			Item* newGround = newTile->ground.get();
			if (oldGround && newGround) {
				newGround->setActionID(oldGround->getActionID());
				newGround->setUniqueID(oldGround->getUniqueID());
			}

			TileOperations::select(newTile.get());
			action->addChange(std::make_unique<Change>(std::move(newTile)));
		}
	}
	editor.addAction(std::move(action));
}

bool SelectionOperations::rotateSelection(Editor& editor, bool clockwise) {
	if (editor.selection.empty()) {
		return false;
	}

	std::unique_ptr<Action> action = editor.actionQueue->createAction(ACTION_ROTATE);
	bool changed = false;

	for (Tile* tile : editor.selection) {
		if (!tile) {
			continue;
		}

		std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
		const bool tile_changed = RotateSelectedTileContents(*new_tile, clockwise, true);

		if (tile_changed) {
			action->addChange(std::make_unique<Change>(std::move(new_tile)));
			changed = true;
		}
	}

	if (!changed) {
		return false;
	}

	editor.addAction(std::move(action));
	g_gui.RefreshView();
	return true;
}

void SelectionOperations::moveSelection(Editor& editor, Position offset) {
	std::unique_ptr<BatchAction> batchAction = editor.actionQueue->createBatch(ACTION_MOVE); // Our saved action batch, for undo!
	std::unique_ptr<Action> action;

	// Remove tiles from the map
	action = editor.actionQueue->createAction(batchAction.get()); // Our action!
	bool doborders = false;
	TileSet tmp_storage;

	// Update the tiles with the new positions
	for (Tile* tile : editor.selection) {
		// First we get the old tile and it's position

		// Create the duplicate source tile, which will replace the old one later
		std::unique_ptr<Tile> new_src_tile = TileOperations::deepCopy(tile, editor.map);

		std::unique_ptr<Tile> tmp_storage_tile = editor.map.allocator(tile->getLocation());

		// Get all the selected items from the NEW source tile and iterate through them
		// This transfers ownership to the temporary tile
		auto tile_selection = TileOperations::popSelectedItems(new_src_tile.get());
		for (auto& item : tile_selection) {
			// Add the copied item to the new destination tile,
			tmp_storage_tile->addItem(std::move(item));
		}
		// Move spawns
		if (new_src_tile->spawn && new_src_tile->spawn->isSelected()) {
			tmp_storage_tile->spawn = std::move(new_src_tile->spawn);
		}
		// Move creatures
		if (new_src_tile->creature && new_src_tile->creature->isSelected()) {
			tmp_storage_tile->creature = std::move(new_src_tile->creature);
		}

		// Move house data & tile status if ground is transferred
		if (tmp_storage_tile->ground) {
			tmp_storage_tile->house_id = new_src_tile->house_id;
			new_src_tile->house_id = 0;
			tmp_storage_tile->setMapFlags(new_src_tile->getMapFlags());
			new_src_tile->setMapFlags(TILESTATE_NONE);
			tmp_storage_tile->setZoneIds(new_src_tile->getZoneIds());
			new_src_tile->setZoneIds({});
			doborders = true;
		}

		tmp_storage.push_back(tmp_storage_tile.release());
		// Add the tile copy to the action
		action->addChange(std::make_unique<Change>(std::move(new_src_tile)));
	}
	// Commit changes to map
	batchAction->addAndCommitAction(std::move(action));

	// Remove old borders (and create some new?)
	if (g_settings.getInteger(Config::USE_AUTOMAGIC) && g_settings.getInteger(Config::BORDERIZE_DRAG) && editor.selection.size() < size_t(g_settings.getInteger(Config::BORDERIZE_DRAG_THRESHOLD))) {
		action = editor.actionQueue->createAction(batchAction.get());
		TileList borderize_tiles;
		// Go through all modified (selected) tiles (might be slow)
		for (Tile* tile : tmp_storage) {
			Position pos = tile->getPosition();
			// Go through all neighbours
			Tile* t;
			t = editor.map.getTile(pos.x, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x - 1, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x + 1, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x - 1, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x + 1, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x - 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
			t = editor.map.getTile(pos.x + 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
			}
		}
		// Remove duplicates
		borderize_tiles.sort();
		borderize_tiles.unique();
		// Do le borders!
		for (Tile* tile : borderize_tiles) {
			std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
			if (doborders) {
				TileOperations::borderize(new_tile.get(), &editor.map);
			}
			TileOperations::wallize(new_tile.get(), &editor.map);
			TileOperations::tableize(new_tile.get(), &editor.map);
			TileOperations::carpetize(new_tile.get(), &editor.map);
			if (tile->ground && tile->ground->isSelected()) {
				TileOperations::selectGround(new_tile.get());
			}
			action->addChange(std::make_unique<Change>(std::move(new_tile)));
		}
		// Commit changes to map
		batchAction->addAndCommitAction(std::move(action));
	}

	const bool merge_move = g_settings.getInteger(Config::MERGE_MOVE) != 0;
	// Where a moved tile lands; tiles moved off the floor range are dropped.
	const auto destination_of = [&offset](const Tile& moved) -> std::optional<Position> {
		const Position pos = moved.getPosition() - offset;
		return pos.z < 0 || pos.z > MAP_MAX_LAYER ? std::nullopt : std::optional<Position>(pos);
	};
	// A moved tile with ground replaces the destination tile unless "Merge move" is on.
	const auto replaces_destination = [merge_move](const Tile& moved) {
		return !merge_move && moved.ground != nullptr;
	};

	// Moved creatures are checked against the map as the move leaves it (#1173): moved spawns reach
	// them too (they are not back on the map yet), and destination spawns the move replaces no longer do.
	TileOperations::CreatureArrival arrival;
	arrival.auto_create_spawn = g_settings.getBoolean(Config::AUTO_CREATE_SPAWN);
	arrival.spawn_kinds = editor.map.supportsZones();
	for (const Tile* tile : tmp_storage) {
		if (const auto pos = destination_of(*tile)) {
			arrival.noteIncomingTile(*tile, *pos, editor.map.getTile(*pos), replaces_destination(*tile));
		}
	}
	// A moved creature the rules reject, with the position it came from.
	struct RejectedCreature {
		Position source;
		CreaturePlacement::Result reason;
		std::unique_ptr<Creature> creature;
	};
	std::vector<RejectedCreature> rejected_creatures;
	// Where a moved tile changed the map; a rejected creature does not go back to such a tile.
	std::vector<Position> landed_positions;

	// New action for adding the destination tiles
	action = editor.actionQueue->createAction(batchAction.get());
	for (Tile* tile : tmp_storage) {
		const std::optional<Position> destination = destination_of(*tile);
		if (!destination) {
			delete tile;
			continue;
		}
		const Position source_position = tile->getPosition();
		// Create the duplicate dest tile, which will replace the old one later
		TileLocation* location = editor.map.createTileL(*destination);
		Tile* old_dest_tile = location->get();
		std::unique_ptr<Tile> new_dest_tile;
		const bool brings_creature = tile->creature != nullptr;
		const bool brings_only_creature = TileOperations::holdsOnlyCreature(*tile);
		// The destination's creature a moved one replaces in a merge, until the moved one is accepted.
		std::unique_ptr<Creature> displaced;

		if (!replaces_destination(*tile)) {
			// Move items
			if (old_dest_tile) {
				new_dest_tile = TileOperations::deepCopy(old_dest_tile, editor.map);
				ASSERT(new_dest_tile);
			} else {
				new_dest_tile = editor.map.allocator(location);
			}
			displaced = TileOperations::mergeIncoming(new_dest_tile.get(), tile, &editor.map);
			// Removing old tile from memory since we merged it
			delete tile;
		} else {
			// Replace tile instead of just merge
			tile->setLocation(location);
			new_dest_tile.reset(tile);
		}

		// A moved creature follows the creature brush's placement rules (#1173).
		if (brings_creature) {
			TileOperations::ArrivalResult arrived = TileOperations::placeArrivingCreature(new_dest_tile.get(), arrival, std::move(displaced));
			const bool rejected = arrived.rejected != nullptr;
			if (rejected) {
				rejected_creatures.push_back({ source_position, arrived.result, std::move(arrived.rejected) });
			}
			// When the rejected creature was all the tile brought, the destination stays as it was:
			// no change, no undo entry and no empty tile on void (as for smears).
			if (rejected && brings_only_creature) {
				continue;
			}
		}

		landed_positions.push_back(*destination);
		action->addChange(std::make_unique<Change>(std::move(new_dest_tile)));
	}

	// Commit changes to the map
	batchAction->addAndCommitAction(std::move(action));

	// A rejected creature does not move: it keeps its place on its source tile, like a creature that
	// was not selected, as long as that tile still has ground or items to stand on and no moved tile
	// has landed there (its flags and spawn were never checked against the creature). Otherwise it is
	// left out (reported; undo restores it).
	CreaturePlacement::LeftOut stayed;
	CreaturePlacement::LeftOut left_out;
	if (!rejected_creatures.empty()) {
		action = editor.actionQueue->createAction(batchAction.get());
		for (RejectedCreature& rejected : rejected_creatures) {
			const Tile* source = editor.map.getTile(rejected.source);
			const bool footing = source && (source->ground || !source->items.empty());
			const bool landed = std::ranges::find(landed_positions, rejected.source) != landed_positions.end();
			if (!CreaturePlacement::StaysOnSource(footing, source && source->creature, landed)) {
				left_out.add(rejected.reason);
				continue;
			}
			stayed.add(rejected.reason);
			std::unique_ptr<Tile> restored = TileOperations::deepCopy(source, editor.map);
			restored->creature = std::move(rejected.creature);
			// It is no longer part of the moved selection.
			restored->creature->deselect();
			TileOperations::updateSelectionState(restored.get());
			action->addChange(std::make_unique<Change>(std::move(restored)));
		}
		if (action->size() > 0) {
			batchAction->addAndCommitAction(std::move(action));
		}
	}
	std::string rejected_status = CreaturePlacement::DescribeLeftOut(stayed, "moved creature", "stayed in place");
	if (const std::string lost = CreaturePlacement::DescribeLeftOut(left_out, "moved creature", "left out"); !lost.empty()) {
		rejected_status += rejected_status.empty() ? lost : ' ' + lost;
	}

	// Create borders
	if (g_settings.getInteger(Config::USE_AUTOMAGIC) && g_settings.getInteger(Config::BORDERIZE_DRAG) && editor.selection.size() < size_t(g_settings.getInteger(Config::BORDERIZE_DRAG_THRESHOLD))) {
		action = editor.actionQueue->createAction(batchAction.get());
		TileList borderize_tiles;
		// Go through all modified (selected) tiles (might be slow)
		for (Tile* tile : editor.selection) {
			bool add_me = false; // If this tile is touched
			Position pos = tile->getPosition();
			// Go through all neighbours
			Tile* t;
			t = editor.map.getTile(pos.x - 1, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x + 1, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x + 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x - 1, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x + 1, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x - 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = editor.map.getTile(pos.x + 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			if (add_me) {
				borderize_tiles.push_back(tile);
			}
		}
		// Remove duplicates
		borderize_tiles.sort();
		borderize_tiles.unique();
		// Do le borders!
		for (Tile* tile : borderize_tiles) {
			if (tile->ground) {
				if (tile->ground->getGroundBrush()) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);

					if (doborders) {
						TileOperations::borderize(new_tile.get(), &editor.map);
					}

					TileOperations::wallize(new_tile.get(), &editor.map);
					TileOperations::tableize(new_tile.get(), &editor.map);
					TileOperations::carpetize(new_tile.get(), &editor.map);
					if (tile->ground->isSelected()) {
						TileOperations::selectGround(new_tile.get());
					}

					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			}
		}
		// Commit changes to map
		batchAction->addAndCommitAction(std::move(action));
	}

	// Store the action for undo
	editor.addBatch(std::move(batchAction));
	editor.selection.updateSelectionCount();
	// After the selection count, which writes the same status field.
	if (!rejected_status.empty()) {
		g_gui.SetStatusText(wxstr(rejected_status));
	}
}

void SelectionOperations::destroySelection(Editor& editor) {
	if (editor.selection.empty()) {
		g_gui.SetStatusText("No selected items to delete.");
	} else {
		int tile_count = 0;
		int item_count = 0;
		PositionList tilestoborder;

		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DELETE_TILES);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

		for (Tile* tile : editor.selection) {
			tile_count++;

			std::unique_ptr<Tile> newtile = TileOperations::deepCopy(tile, editor.map);

			auto tile_selection = TileOperations::popSelectedItems(newtile.get());
			for (auto& item : tile_selection) {
				++item_count;
				// Items are deleted when the unique_ptr in tile_selection goes out of scope
			}

			// Clear zones when deleting selected ground, matching cut and move behavior
			if ((tile->ground && !newtile->ground) || newtile->empty()) {
				newtile->setZoneIds({});
			}

			if (newtile->creature && newtile->creature->isSelected()) {
				newtile->creature.reset();
			}

			if (newtile->spawn && newtile->spawn->isSelected()) {
				newtile->spawn.reset();
			}

			if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
				for (int y = -1; y <= 1; y++) {
					for (int x = -1; x <= 1; x++) {
						tilestoborder.push_back(
							Position(tile->getX() + x, tile->getY() + y, tile->getZ())
						);
					}
				}
			}
			action->addChange(std::make_unique<Change>(std::move(newtile)));
		}

		batch->addAndCommitAction(std::move(action));

		if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
			// Remove duplicates
			tilestoborder.sort();
			tilestoborder.unique();

			action = editor.actionQueue->createAction(batch.get());
			for (const Position& pos : tilestoborder) {
				TileLocation* location = editor.map.createTileL(pos);
				Tile* tile = location->get();

				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					TileOperations::borderize(new_tile.get(), &editor.map);
					TileOperations::wallize(new_tile.get(), &editor.map);
					TileOperations::tableize(new_tile.get(), &editor.map);
					TileOperations::carpetize(new_tile.get(), &editor.map);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				} else {
					std::unique_ptr<Tile> new_tile = editor.map.allocator(location);
					TileOperations::borderize(new_tile.get(), &editor.map);
					if (!new_tile->empty()) {
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				}
			}

			batch->addAndCommitAction(std::move(action));
		}

		editor.addBatch(std::move(batch));
		wxString ss;
		ss << "Deleted " << tile_count << " tile" << (tile_count > 1 ? "s" : "") << " (" << item_count << " item" << (item_count > 1 ? "s" : "") << ")";
		g_gui.SetStatusText(ss);
	}
}
