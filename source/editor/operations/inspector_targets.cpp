//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "editor/operations/inspector_targets.h"

#include "editor/action.h"
#include "editor/action_queue.h"
#include "editor/editor.h"
#include "game/item.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"
#include "map/tile_stack_rows.h"

#include <algorithm>
#include <map>
#include <memory>
#include <vector>

namespace {

	Item* ItemAtRow(Tile& tile, int stack_row) {
		const auto row = TileStackRows::Resolve(stack_row, tile.ground != nullptr, tile.items.size());
		if (!row) {
			return nullptr;
		}
		return row->is_ground ? tile.ground.get() : tile.items[row->item_index].get();
	}

	// Positions in a stable order, so the action's changes do not depend on the target order.
	std::map<Position, std::vector<InspectorItemTarget>> ByPosition(std::span<const InspectorItemTarget> targets) {
		std::map<Position, std::vector<InspectorItemTarget>> grouped;
		for (const InspectorItemTarget& target : targets) {
			grouped[target.position].push_back(target);
		}
		return grouped;
	}

} // namespace

namespace InspectorTargets {

	Item* Resolve(Tile* tile, const InspectorItemTarget& target) {
		if (!tile) {
			return nullptr;
		}
		if (!target.stack_row) {
			return nullptr;
		}
		Item* item = ItemAtRow(*tile, *target.stack_row);
		return (item && item->getID() == target.id) ? item : nullptr;
	}

	bool Apply(Editor& editor, std::span<const InspectorItemTarget> targets, const std::function<bool(Item&)>& mutate) {
		std::unique_ptr<Action> action;
		for (const auto& [position, at_position] : ByPosition(targets)) {
			Tile* tile = editor.map.getTile(position);
			if (!tile) {
				continue;
			}
			std::unique_ptr<Tile> copy = TileOperations::deepCopy(tile, editor.map);
			bool changed = false;
			for (const InspectorItemTarget& target : at_position) {
				if (Item* item = Resolve(copy.get(), target)) {
					changed = mutate(*item) || changed;
				}
			}
			if (!changed) {
				continue;
			}
			if (!action) {
				action = editor.actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
			}
			action->addChange(std::make_unique<Change>(std::move(copy)));
		}
		if (!action) {
			return false;
		}
		editor.addAction(std::move(action));
		return true;
	}

	bool Delete(Editor& editor, std::span<const InspectorItemTarget> targets) {
		std::unique_ptr<Action> action;
		for (auto& [position, at_position] : ByPosition(targets)) {
			Tile* tile = editor.map.getTile(position);
			if (!tile) {
				continue;
			}
			// Highest rows first, so the rows still to remove keep their index.
			std::sort(at_position.begin(), at_position.end(), [](const auto& a, const auto& b) {
				return a.stack_row > b.stack_row;
			});
			std::unique_ptr<Tile> copy = TileOperations::deepCopy(tile, editor.map);
			bool removed = false;
			for (const InspectorItemTarget& target : at_position) {
				if (Item* item = Resolve(copy.get(), target)) {
					removed = TileOperations::removeItem(copy.get(), item) != nullptr || removed;
				}
			}
			if (!removed) {
				continue;
			}
			if (!action) {
				action = editor.actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
			}
			action->addChange(std::make_unique<Change>(std::move(copy)));
		}
		if (!action) {
			return false;
		}
		editor.addAction(std::move(action));
		return true;
	}

	void Select(Editor& editor, std::span<const InspectorItemTarget> targets) {
		// Internal, like Selection::setSingleItem for a panel row pick: no history entry, and the
		// tiles are changed in place, so a tile that keeps a target loses its other selections.
		editor.selection.start(Selection::INTERNAL);
		editor.selection.clear();
		for (const InspectorItemTarget& target : targets) {
			Tile* tile = editor.map.getTile(target.position);
			if (Item* item = Resolve(tile, target)) {
				editor.selection.add(tile, item);
			}
		}
		editor.selection.finish(Selection::INTERNAL);
	}

} // namespace InspectorTargets
