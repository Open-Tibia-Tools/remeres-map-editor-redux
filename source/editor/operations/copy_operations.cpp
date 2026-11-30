//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "editor/operations/copy_operations.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "map/tile_operations.h"
#include "ui/gui.h"
#include "game/creature.h"
#include "game/spawn.h"
#include "map/map.h"
#include "editor/action.h"
#include "editor/action_queue.h"
#include "app/settings.h"
#include "brushes/creature/creature_left_out.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <sstream>

void CopyOperations::copy(Editor& editor, CopyBuffer& buffer, int floor) {
	if (editor.selection.empty()) {
		g_gui.SetStatusText("No tiles to copy.");
		return;
	}

	buffer.clear();
	buffer.tiles = std::make_unique<BaseMap>();

	int tile_count = 0;
	int item_count = 0;
	int min_x = std::numeric_limits<int>::max();
	int min_y = std::numeric_limits<int>::max();

	for (Tile* tile : editor.selection) {
		++tile_count;

		Tile* copied_tile = buffer.tiles->createTile(tile->getX(), tile->getY(), tile->getZ());

		if (tile->ground && tile->ground->isSelected()) {
			copied_tile->house_id = tile->house_id;
			copied_tile->setMapFlags(tile->getMapFlags());
			copied_tile->setZoneIds(tile->getZoneIds());
		}

		auto tile_selection = TileOperations::getSelectedItems(tile);

		for (auto* item : tile_selection) {
			++item_count;
			// Copy items to copybuffer
			copied_tile->addItem(item->deepCopy());
		}

		if (tile->creature && tile->creature->isSelected()) {
			copied_tile->creature = tile->creature->deepCopy();
		}
		if (tile->spawn && tile->spawn->isSelected()) {
			copied_tile->spawn = tile->spawn->deepCopy();
		}

		min_x = std::min(min_x, copied_tile->getX());
		min_y = std::min(min_y, copied_tile->getY());
	}

	buffer.copyPos = Position(min_x, min_y, floor);

	std::ostringstream ss;
	ss << "Copied " << tile_count << " tile" << (tile_count > 1 ? "s" : "") << " (" << item_count << " item" << (item_count > 1 ? "s" : "") << ")";
	g_gui.SetStatusText(wxstr(ss.str()));
}

void CopyOperations::cut(Editor& editor, CopyBuffer& buffer, int floor) {
	if (editor.selection.empty()) {
		g_gui.SetStatusText("No tiles to cut.");
		return;
	}

	buffer.clear();
	buffer.tiles = std::make_unique<BaseMap>();

	int tile_count = 0;
	int item_count = 0;
	int min_x = std::numeric_limits<int>::max();
	int min_y = std::numeric_limits<int>::max();

	std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_CUT_TILES);
	std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

	PositionList tilestoborder;

	for (Tile* tile : editor.selection) {
		tile_count++;

		std::unique_ptr<Tile> newtile = TileOperations::deepCopy(tile, editor.map);
		Tile* copied_tile = buffer.tiles->createTile(tile->getX(), tile->getY(), tile->getZ());

		if (tile->ground && tile->ground->isSelected()) {
			copied_tile->house_id = newtile->house_id;
			newtile->house_id = 0;
			copied_tile->setMapFlags(tile->getMapFlags());
			newtile->setMapFlags(TILESTATE_NONE);
			copied_tile->setZoneIds(newtile->getZoneIds());
			newtile->setZoneIds({});
		}

		auto tile_selection = TileOperations::popSelectedItems(newtile.get());

		for (auto& item : tile_selection) {
			item_count++;
			// Add items to copybuffer
			copied_tile->addItem(std::move(item));
		}

		if (newtile->creature && newtile->creature->isSelected()) {
			copied_tile->creature = std::move(newtile->creature);
		}

		if (newtile->spawn && newtile->spawn->isSelected()) {
			copied_tile->spawn = std::move(newtile->spawn);
		}

		min_x = std::min(min_x, copied_tile->getX());
		min_y = std::min(min_y, copied_tile->getY());

		if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
			for (int y = -1; y <= 1; y++) {
				for (int x = -1; x <= 1; x++) {
					tilestoborder.push_back(Position(tile->getX() + x, tile->getY() + y, tile->getZ()));
				}
			}
		}
		action->addChange(std::make_unique<Change>(std::move(newtile)));
	}

	buffer.copyPos = Position(min_x, min_y, floor);

	batch->addAndCommitAction(std::move(action));

	// Remove duplicates
	tilestoborder.sort();
	tilestoborder.unique();

	if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
		action = editor.actionQueue->createAction(batch.get());
		for (const Position& pos : tilestoborder) {
			TileLocation* location = editor.map.createTileL(pos);
			if (location->get()) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(location->get(), editor.map);
				TileOperations::borderize(new_tile.get(), &editor.map);
				TileOperations::wallize(new_tile.get(), &editor.map);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				TileOperations::borderize(new_tile.get(), &editor.map);
				if (new_tile->size()) {
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			}
		}

		batch->addAndCommitAction(std::move(action));
	}

	editor.addBatch(std::move(batch));
	std::stringstream ss;
	ss << "Cut out " << tile_count << " tile" << (tile_count > 1 ? "s" : "") << " (" << item_count << " item" << (item_count > 1 ? "s" : "") << ")";
	g_gui.SetStatusText(wxstr(ss.str()));
}

void CopyOperations::paste(Editor& editor, CopyBuffer& buffer, const Position& toPosition) {
	if (!buffer.tiles) {
		return;
	}

	std::unique_ptr<BatchAction> batchAction = editor.actionQueue->createBatch(ACTION_PASTE_TILES);
	std::unique_ptr<Action> action = editor.actionQueue->createAction(batchAction.get());
	const bool merge_paste = g_settings.getInteger(Config::MERGE_PASTE) != 0;
	// Where a buffer tile lands; tiles landing off the map are not pasted.
	const auto destination_of = [&buffer, &toPosition](const Tile& buffer_tile) -> std::optional<Position> {
		const Position pos = buffer_tile.getPosition() - buffer.copyPos + toPosition;
		return pos.isValid() ? std::optional<Position>(pos) : std::nullopt;
	};
	// A pasted tile with ground replaces the destination tile unless "Merge paste" is on.
	const auto replaces_destination = [merge_paste](const Tile& buffer_tile) {
		return !merge_paste && buffer_tile.ground != nullptr;
	};

	// Pasted creatures are checked against the map as the paste leaves it (#1173): pasted spawns
	// reach them too, and destination spawns the paste replaces no longer do.
	TileOperations::CreatureArrival arrival;
	arrival.auto_create_spawn = g_settings.getBoolean(Config::AUTO_CREATE_SPAWN);
	arrival.spawn_kinds = editor.map.supportsZones();
	for (TileLocation& location : *buffer.tiles) {
		if (const Tile* buffer_tile = location.get()) {
			if (const auto pos = destination_of(*buffer_tile)) {
				arrival.noteIncomingTile(*buffer_tile, *pos, editor.map.getTile(*pos), replaces_destination(*buffer_tile));
			}
		}
	}
	CreaturePlacement::LeftOut left_out;
	for (TileLocation& location : *buffer.tiles) {
		Tile* buffer_tile = location.get();
		if (!buffer_tile) {
			continue;
		}
		const std::optional<Position> destination = destination_of(*buffer_tile);
		if (!destination) {
			continue;
		}
		const Position pos = *destination;

		TileLocation* dest_location = editor.map.createTileL(pos);
		std::unique_ptr<Tile> copy_tile = TileOperations::deepCopy(buffer_tile, editor.map);
		if (!editor.map.supportsZones() && copy_tile->hasZones()) {
			copy_tile->setZoneIds({});
		}
		// Checked on the tile as it is pasted (zones stripped above), before a merge empties it.
		const bool brings_only_creature = TileOperations::holdsOnlyCreature(*copy_tile);
		Tile* old_dest_tile = dest_location->get();
		std::unique_ptr<Tile> new_dest_tile_ptr;
		// The destination's creature a pasted one replaces in a merge, until the pasted one is accepted.
		std::unique_ptr<Creature> displaced;
		copy_tile->setLocation(dest_location);

		if (!replaces_destination(*buffer_tile)) {
			if (old_dest_tile) {
				new_dest_tile_ptr = TileOperations::deepCopy(old_dest_tile, editor.map);
			} else {
				new_dest_tile_ptr = editor.map.allocator(dest_location);
			}
			// copy_tile may be partially moved-from after the merge call
			displaced = TileOperations::mergeIncoming(new_dest_tile_ptr.get(), copy_tile.get(), &editor.map);
		} else {
			// If the copied tile has ground, replace target tile
			new_dest_tile_ptr = std::move(copy_tile);
		}

		// A pasted creature follows the creature brush's placement rules (#1173).
		if (buffer_tile->creature) {
			// A rejected creature is simply not pasted; the copy buffer keeps it.
			const CreaturePlacement::Result placed = TileOperations::placeArrivingCreature(new_dest_tile_ptr.get(), arrival, std::move(displaced)).result;
			left_out.add(placed);
			// When the rejected creature was all the tile brought, the destination stays as it was:
			// no change, no undo entry and no empty tile on void (as for smears).
			if (placed != CreaturePlacement::Result::Allowed && brings_only_creature) {
				continue;
			}
		}

		// Add all surrounding tiles to the map, so they get borders
		editor.map.createTile(pos.x - 1, pos.y - 1, pos.z);
		editor.map.createTile(pos.x, pos.y - 1, pos.z);
		editor.map.createTile(pos.x + 1, pos.y - 1, pos.z);
		editor.map.createTile(pos.x - 1, pos.y, pos.z);
		editor.map.createTile(pos.x + 1, pos.y, pos.z);
		editor.map.createTile(pos.x - 1, pos.y + 1, pos.z);
		editor.map.createTile(pos.x, pos.y + 1, pos.z);
		editor.map.createTile(pos.x + 1, pos.y + 1, pos.z);

		action->addChange(std::make_unique<Change>(std::move(new_dest_tile_ptr)));
	}
	batchAction->addAndCommitAction(std::move(action));
	if (left_out.total() > 0) {
		g_gui.SetStatusText(wxstr(CreaturePlacement::DescribeLeftOut(left_out, "pasted creature", "left out (still in the copy buffer)")));
	}

	if (g_settings.getInteger(Config::USE_AUTOMAGIC) && g_settings.getInteger(Config::BORDERIZE_PASTE)) {
		action = editor.actionQueue->createAction(batchAction.get());
		TileList borderize_tiles;
		Map& map = editor.map;

		// Go through all modified (selected) tiles (might be slow)
		for (TileLocation& location : *buffer.tiles) {
			bool add_me = false; // If this tile is touched
			Position pos = location.getPosition() - buffer.copyPos + toPosition;
			if (pos.z < 0 || pos.z >= MAP_LAYERS) {
				continue;
			}
			// Go through all neighbours
			Tile* t;
			t = map.getTile(pos.x - 1, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x + 1, pos.y - 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x - 1, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x + 1, pos.y, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x - 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			t = map.getTile(pos.x + 1, pos.y + 1, pos.z);
			if (t && !t->isSelected()) {
				borderize_tiles.push_back(t);
				add_me = true;
			}
			if (add_me) {
				borderize_tiles.push_back(map.getTile(pos));
			}
		}
		// Remove duplicates
		borderize_tiles.sort();
		borderize_tiles.unique();

		for (Tile* tile : borderize_tiles) {
			if (tile) {
				std::unique_ptr<Tile> newTile = TileOperations::deepCopy(tile, editor.map);
				TileOperations::borderize(newTile.get(), &map);

				if (tile->ground && tile->ground->isSelected()) {
					TileOperations::selectGround(newTile.get());
				}

				TileOperations::wallize(newTile.get(), &map);
				action->addChange(std::make_unique<Change>(std::move(newTile)));
			}
		}

		// Commit changes to map
		batchAction->addAndCommitAction(std::move(action));
	}

	editor.addBatch(std::move(batchAction));
}
