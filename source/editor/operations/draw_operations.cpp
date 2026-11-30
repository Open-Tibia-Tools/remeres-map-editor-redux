//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include <format>
#include "editor/operations/draw_operations.h"
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <array>
#include <span>
#include "editor/editor.h"
#include "editor/action_queue.h"
#include "ui/gui.h"
#include "brushes/managers/doodad_preview_manager.h"
#include "brushes/brush.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/border/optional_border_brush.h"
#include "brushes/house/house_exit_brush.h"
#include "brushes/waypoint/waypoint_brush.h"
#include "brushes/town/town_temple_brush.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/carpet/carpet_brush.h"
#include "brushes/table/table_brush.h"
#include "brushes/creature/creature_brush.h"
#include "brushes/spawn/spawn_brush.h"
#include "brushes/door/door_brush.h"
#include "game/town.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"
#include "app/settings.h"

namespace {

	void drawDoodad(Editor& editor, DoodadBrush* brush, Position offset, bool alt, bool dodraw) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());
		BaseMap* buffer_map = g_doodad_preview.GetBufferMap();

		Position delta_pos = offset - Position(0x8000, 0x8000, 0x8);
		PositionList tilestoborder;

		for (auto& tile_ptr : *buffer_map) {
			auto* buffer_tile = tile_ptr.get();
			Position pos = buffer_tile->getPosition() + delta_pos;
			if (!pos.isValid()) {
				continue;
			}

			auto* location = editor.map.createTileL(pos);
			auto* tile = location->get();

			if (!dodraw) {
				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					brush->undraw(&editor.map, new_tile.get());
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
				tilestoborder.push_back(pos);
				continue;
			}

			if (brush->placeOnBlocking() || alt) {
				if (tile) {
					bool place = true;
					if (!brush->placeOnDuplicate() && !alt) {
						for (const auto& item : tile->items) {
							if (brush->ownsItem(item.get())) {
								place = false;
								break;
							}
						}
					}
					if (place) {
						std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
						SelectionOperations::removeDuplicateWalls(buffer_tile, new_tile.get());
						SelectionOperations::doSurroundingBorders(brush, tilestoborder, buffer_tile, new_tile.get());
						auto buffer_tile_copy = TileOperations::deepCopy(buffer_tile, *buffer_map);
						TileOperations::merge(new_tile.get(), buffer_tile_copy.get(), &editor.map);
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				} else {
					std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
					SelectionOperations::removeDuplicateWalls(buffer_tile, new_tile.get());
					SelectionOperations::doSurroundingBorders(brush, tilestoborder, buffer_tile, new_tile.get());
					auto buffer_tile_copy = TileOperations::deepCopy(buffer_tile, *buffer_map);
					TileOperations::merge(new_tile.get(), buffer_tile_copy.get(), &editor.map);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			} else {
				if (tile && !tile->isBlocking()) {
					bool place = true;
					if (!brush->placeOnDuplicate() && !alt) {
						for (const auto& item : tile->items) {
							if (brush->ownsItem(item.get())) {
								place = false;
								break;
							}
						}
					}
					if (place) {
						std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
						SelectionOperations::removeDuplicateWalls(buffer_tile, new_tile.get());
						SelectionOperations::doSurroundingBorders(brush, tilestoborder, buffer_tile, new_tile.get());
						auto buffer_tile_copy = TileOperations::deepCopy(buffer_tile, *buffer_map);
						TileOperations::merge(new_tile.get(), buffer_tile_copy.get(), &editor.map);
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				}
			}
		}
		batch->addAndCommitAction(std::move(action));

		if (!tilestoborder.empty()) {
			action = editor.actionQueue->createAction(batch.get());

			// Remove duplicates
			tilestoborder.sort();
			tilestoborder.unique();

			for (const auto& pos : tilestoborder) {
				Tile* tile = editor.map.getTile(pos);
				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					TileOperations::borderize(new_tile.get(), &editor.map);
					TileOperations::wallize(new_tile.get(), &editor.map);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			}
			batch->addAndCommitAction(std::move(action));
		}
		editor.addBatch(std::move(batch), 2);
	}

	template <typename T>
	void drawGroundOrEraserImpl(Editor& editor, T* brush, const PositionVector& tilestodraw, PositionVector& tilestoborder, bool alt, bool dodraw) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

		std::pair<bool, GroundBrush*> param_obj;
		std::pair<bool, GroundBrush*>* param = nullptr;
		BorderUpdate::Options border_options;
		if constexpr (std::is_same_v<T, GroundBrush>) {
			border_options = DrawOperations::groundBorderOptions(brush);
			if (alt) {
				param_obj = editor.replace_brush
					? std::pair<bool, GroundBrush*> { false, editor.replace_brush }
					: std::pair<bool, GroundBrush*> { true, nullptr };
				param = &param_obj;
			}
		}

		for (const auto& drawPos : tilestodraw) {
			auto* location = editor.map.createTileL(drawPos);
			auto* tile = location->get();
			if (tile) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
				// A scoped update leaves other brushes' borders in place; the border
				// pass below removes the active brush's own stale ones.
				if (g_settings.getInteger(Config::USE_AUTOMAGIC) && !border_options.preservesOtherBrushes()) {
					TileOperations::cleanBorders(new_tile.get());
				}

				if (dodraw) {
					brush->draw(&editor.map, new_tile.get(), param);
				} else {
					brush->undraw(&editor.map, new_tile.get());
					tilestoborder.push_back(drawPos);
				}
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else if (dodraw) {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				brush->draw(&editor.map, new_tile.get(), param);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			}
		}

		// Commit changes to map
		batch->addAndCommitAction(std::move(action));

		if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
			// Do borders!
			action = editor.actionQueue->createAction(batch.get());
			for (const auto& borderPos : tilestoborder) {
				auto* location = editor.map.createTileL(borderPos);
				auto* tile = location->get();
				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					if (brush->template is<EraserBrush>()) {
						TileOperations::wallize(new_tile.get(), &editor.map);
						TileOperations::tableize(new_tile.get(), &editor.map);
						TileOperations::carpetize(new_tile.get(), &editor.map);
					}
					TileOperations::borderize(new_tile.get(), &editor.map, border_options);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				} else {
					std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
					if (brush->template is<EraserBrush>()) {
						// There are no carpets/tables/walls on empty tiles...
						// new_tile->wallize(map);
						// new_tile->tableize(map);
						// new_tile->carpetize(map);
					}
					TileOperations::borderize(new_tile.get(), &editor.map, border_options);
					if (!new_tile->empty()) {
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				}
			}
			batch->addAndCommitAction(std::move(action));
		}

		editor.addBatch(std::move(batch), 2);
	}

	void drawGroundOrEraser(Editor& editor, GroundBrush* brush, const PositionVector& tilestodraw, PositionVector& tilestoborder, bool alt, bool dodraw) {
		drawGroundOrEraserImpl(editor, brush, tilestodraw, tilestoborder, alt, dodraw);
	}

	void drawGroundOrEraser(Editor& editor, EraserBrush* brush, const PositionVector& tilestodraw, PositionVector& tilestoborder, bool alt, bool dodraw) {
		drawGroundOrEraserImpl(editor, brush, tilestodraw, tilestoborder, alt, dodraw);
	}

	void drawWall(Editor& editor, WallBrush* brush, const PositionVector& tilestodraw, PositionVector& tilestoborder, bool alt, bool dodraw) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

		if (alt && dodraw) {
			// This is exempt from USE_AUTOMAGIC
			g_doodad_preview.GetBufferMap()->clear();
			BaseMap* draw_map = g_doodad_preview.GetBufferMap();

			const bool is_multi_tile = tilestodraw.size() > 1;
			bool special = !is_multi_tile;
			for (const auto& drawPos : tilestodraw) {
				auto* location = editor.map.createTileL(drawPos);
				auto* tile = location->get();
				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					if (is_multi_tile) {
						TileOperations::cleanWalls(new_tile.get(), brush);
					}
					brush->draw(draw_map, new_tile.get(), special ? &special : nullptr);
					(void)draw_map->setTile(drawPos, std::move(new_tile));
				} else {
					std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
					brush->draw(draw_map, new_tile.get(), special ? &special : nullptr);
					(void)draw_map->setTile(drawPos, std::move(new_tile));
				}
			}
			// Iterate over the map instead of tilestodraw to avoid duplicates!
			for (MapIterator it = draw_map->begin(); it != draw_map->end(); ++it) {
				Tile* tile = it->get();
				if (tile) {
					TileOperations::wallize(tile, draw_map);
					action->addChange(std::make_unique<Change>(std::unique_ptr<Tile>(tile)));
				}
			}
			draw_map->clear(false);
			// Commit
			batch->addAndCommitAction(std::move(action));
		} else {
			for (const auto& drawPos : tilestodraw) {
				auto* location = editor.map.createTileL(drawPos);
				auto* tile = location->get();
				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					// Wall cleaning is exempt from automagic
					TileOperations::cleanWalls(new_tile.get(), brush->as<WallBrush>());
					if (dodraw) {
						brush->draw(&editor.map, new_tile.get(), nullptr);
					} else {
						brush->undraw(&editor.map, new_tile.get());
					}
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				} else if (dodraw) {
					std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
					brush->draw(&editor.map, new_tile.get(), nullptr);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			}

			// Commit changes to map
			batch->addAndCommitAction(std::move(action));

			if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
				// Do borders!
				action = editor.actionQueue->createAction(batch.get());
				for (const auto& borderPos : tilestoborder) {
					Tile* tile = editor.map.getTile(borderPos);
					if (tile) {
						std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
						TileOperations::wallize(new_tile.get(), &editor.map);
						// if(*tile == *new_tile) delete new_tile;
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				}
				batch->addAndCommitAction(std::move(action));
			}
		}

		editor.addBatch(std::move(batch), 2);
	}

} // namespace

BorderUpdate::Options DrawOperations::groundBorderOptions(const Brush* brush) {
	BorderUpdate::Options options;
	if (!brush || !brush->is<GroundBrush>()) {
		return options;
	}

	options.placement = BorderUpdate::PlacementFromSetting(g_settings.getInteger(Config::AUTOBORDER_PLACEMENT));
	if (g_settings.getBoolean(Config::AUTOBORDER_CURRENT_BRUSH_ONLY)) {
		options.scope = BorderUpdate::Scope::CurrentBrushOnly;
		options.active_brush = brush->as<GroundBrush>();
	}
	return options;
}

void DrawOperations::draw(Editor& editor, Position offset, bool alt, bool dodraw) {
	Brush* brush = g_gui.GetCurrentBrush();
	if (!brush) {
		return;
	}

	if (brush->is<DoodadBrush>()) {
		drawDoodad(editor, brush->as<DoodadBrush>(), offset, alt, dodraw);
	} else if (brush->is<HouseExitBrush>()) {
		HouseExitBrush* house_exit_brush = brush->as<HouseExitBrush>();
		if (!house_exit_brush->canDraw(&editor.map, offset)) {
			Tile* tile = editor.map.getTile(offset);
			if (house_exit_brush->getHouseID() == 0) {
				g_gui.SetStatusText("Cannot place exit: no house selected.");
			} else if (!tile || !tile->hasGround()) {
				g_gui.SetStatusText("Cannot place house exit on void (tile must have ground).");
			} else if (tile->isHouseTile()) {
				g_gui.SetStatusText("Cannot place house exit inside a house tile (exit must be a walkable tile outside the house).");
			} else if (tile->isBlocking()) {
				g_gui.SetStatusText("Cannot place house exit on a blocking tile (must be a walkable tile outside).");
			}
			return;
		}

		House* house = editor.map.houses.getHouse(house_exit_brush->getHouseID());
		if (!house) {
			return;
		}

		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());
		action->addChange(std::unique_ptr<Change>(Change::Create(house, offset)));
		batch->addAndCommitAction(std::move(action));
		editor.addBatch(std::move(batch), 2);
		g_gui.SetStatusText(wxstr(std::format("House \"{}\" (ID: {}) exit set to ({}, {}, {})", house->name, house->getID(), offset.x, offset.y, offset.z)));
	} else if (brush->is<WaypointBrush>()) {
		WaypointBrush* waypoint_brush = brush->as<WaypointBrush>();
		if (!waypoint_brush->canDraw(&editor.map, offset)) {
			return;
		}

		Waypoint* waypoint = editor.map.waypoints.getWaypoint(waypoint_brush->getWaypoint());
		if (!waypoint || waypoint->pos == offset) {
			return;
		}

		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());
		action->addChange(std::unique_ptr<Change>(Change::Create(waypoint, offset)));
		batch->addAndCommitAction(std::move(action));
		editor.addBatch(std::move(batch), 2);
		g_gui.SetStatusText(wxstr(std::format("Waypoint \"{}\" moved to ({}, {}, {})", waypoint->name, offset.x, offset.y, offset.z)));
	} else if (brush->is<TownTempleBrush>()) {
		TownTempleBrush* temple_brush = brush->as<TownTempleBrush>();
		if (!temple_brush->canDraw(&editor.map, offset)) {
			g_gui.SetStatusText("Cannot set temple position here: tile must have ground.");
			return;
		}

		if (temple_brush->hasPlacementCallback()) {
			temple_brush->invokePlacementCallback(offset);
			g_gui.SelectPreviousBrush();
			return;
		}

		Town* town = editor.map.towns.getTown(temple_brush->getTownID());
		if (!town) {
			return;
		}
		if (town->getTemplePosition() == offset) {
			g_gui.SetStatusText(wxstr(std::format("Town \"{}\" (ID: {}) temple position is already at ({}, {}, {}).", town->getName(), town->getID(), offset.x, offset.y, offset.z)));
			g_gui.SelectPreviousBrush();
			return;
		}

		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());
		action->addChange(std::unique_ptr<Change>(Change::Create(town, offset)));
		batch->addAndCommitAction(std::move(action));
		editor.addBatch(std::move(batch), 2);
		g_gui.SetStatusText(wxstr(std::format("Town \"{}\" (ID: {}) temple position set to ({}, {}, {})", town->getName(), town->getID(), offset.x, offset.y, offset.z)));
		g_gui.SelectPreviousBrush();
		g_gui.RefreshPalettes();
		g_gui.RefreshView();
	} else if (brush->is<WallBrush>()) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());
		// This will only occur with a size 0, when clicking on a tile (not drawing)
		Tile* tile = editor.map.getTile(offset);
		std::unique_ptr<Tile> new_tile;
		if (tile) {
			new_tile = TileOperations::deepCopy(tile, editor.map);
		} else {
			new_tile = editor.map.allocator(editor.map.createTileL(offset));
		}

		if (dodraw) {
			bool b = true;
			brush->as<WallBrush>()->draw(&editor.map, new_tile.get(), &b);
		} else {
			brush->as<WallBrush>()->undraw(&editor.map, new_tile.get());
		}
		action->addChange(std::make_unique<Change>(std::move(new_tile)));
		batch->addAndCommitAction(std::move(action));
		editor.addBatch(std::move(batch), 2);
	} else if (brush->is<SpawnBrush>() || brush->is<CreatureBrush>()) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

		Tile* tile = editor.map.getTile(offset);
		std::unique_ptr<Tile> new_tile;
		if (tile) {
			new_tile = TileOperations::deepCopy(tile, editor.map);
		} else {
			new_tile = editor.map.allocator(editor.map.createTileL(offset));
		}
		int param;
		if (!brush->is<CreatureBrush>()) {
			param = g_gui.GetBrushSize();
		}
		if (dodraw) {
			brush->draw(&editor.map, new_tile.get(), &param);
		} else {
			brush->undraw(&editor.map, new_tile.get());
		}
		action->addChange(std::make_unique<Change>(std::move(new_tile)));
		batch->addAndCommitAction(std::move(action));
		editor.addBatch(std::move(batch), 2);
	}
}

void DrawOperations::draw(Editor& editor, const PositionVector& tilestodraw, bool alt, bool dodraw) {
	Brush* brush = g_gui.GetCurrentBrush();
	if (!brush) {
		return;
	}

#ifdef __DEBUG__
	if (brush->is<GroundBrush>() || brush->is<WallBrush>()) {
		// Wrong function, end call
		return;
	}
#endif

	std::unique_ptr<Action> action = editor.actionQueue->createAction(ACTION_DRAW);

	if (brush->is<OptionalBorderBrush>()) {
		// We actually need to do borders, but on the same tiles we draw to
		for (const auto& drawPos : tilestodraw) {
			auto* location = editor.map.createTileL(drawPos);
			auto* tile = location->get();
			if (tile) {
				if (dodraw) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					brush->draw(&editor.map, new_tile.get());
					TileOperations::borderize(new_tile.get(), &editor.map);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				} else if (!dodraw && tile->hasOptionalBorder()) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					brush->undraw(&editor.map, new_tile.get());
					TileOperations::borderize(new_tile.get(), &editor.map);
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			} else if (dodraw) {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				brush->draw(&editor.map, new_tile.get());
				TileOperations::borderize(new_tile.get(), &editor.map);
				if (new_tile->empty()) {
					continue;
				}
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			}
		}
	} else {

		for (const auto& drawPos : tilestodraw) {
			auto* location = editor.map.createTileL(drawPos);
			auto* tile = location->get();
			if (tile) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
				if (dodraw) {
					brush->draw(&editor.map, new_tile.get(), &alt);
				} else {
					brush->undraw(&editor.map, new_tile.get());
				}
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else if (dodraw) {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				brush->draw(&editor.map, new_tile.get(), &alt);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			}
		}
	}
	editor.addAction(std::move(action), 2);
}

void DrawOperations::draw(Editor& editor, const PositionVector& tilestodraw, PositionVector& tilestoborder, bool alt, bool dodraw) {
	Brush* brush = g_gui.GetCurrentBrush();
	if (!brush) {
		return;
	}

	if (brush->is<GroundBrush>()) {
		drawGroundOrEraser(editor, brush->as<GroundBrush>(), tilestodraw, tilestoborder, alt, dodraw);
	} else if (brush->is<EraserBrush>()) {
		drawGroundOrEraser(editor, brush->as<EraserBrush>(), tilestodraw, tilestoborder, alt, dodraw);
	} else if (brush->is<TableBrush>() || brush->is<CarpetBrush>()) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

		for (const auto& drawPos : tilestodraw) {
			auto* location = editor.map.createTileL(drawPos);
			auto* tile = location->get();
			if (tile) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
				if (dodraw) {
					brush->draw(&editor.map, new_tile.get(), nullptr);
				} else {
					brush->undraw(&editor.map, new_tile.get());
				}
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else if (dodraw) {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				brush->draw(&editor.map, new_tile.get(), nullptr);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			}
		}

		// Commit changes to map
		batch->addAndCommitAction(std::move(action));

		if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
			// Do borders!
			action = editor.actionQueue->createAction(batch.get());
			for (const auto& borderPos : tilestoborder) {
				Tile* tile = editor.map.getTile(borderPos);
				if (brush->is<TableBrush>()) {
					if (tile && tile->hasTable()) {
						std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
						TileOperations::tableize(new_tile.get(), &editor.map);
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				} else if (brush->is<CarpetBrush>()) {
					if (tile && tile->hasCarpet()) {
						std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
						TileOperations::carpetize(new_tile.get(), &editor.map);
						action->addChange(std::make_unique<Change>(std::move(new_tile)));
					}
				}
			}
			batch->addAndCommitAction(std::move(action));
		}

		editor.addBatch(std::move(batch), 2);
	} else if (brush->is<WallBrush>()) {
		drawWall(editor, brush->as<WallBrush>(), tilestodraw, tilestoborder, alt, dodraw);
	} else if (brush->is<DoorBrush>()) {
		std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
		std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());
		DoorBrush* door_brush = brush->as<DoorBrush>();

		// Loop is kind of redundant since there will only ever be one index.
		for (const auto& drawPos : tilestodraw) {
			auto* location = editor.map.createTileL(drawPos);
			auto* tile = location->get();
			if (tile) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
				// Wall cleaning is exempt from automagic
				if (brush->is<WallBrush>()) {
					TileOperations::cleanWalls(new_tile.get(), brush->as<WallBrush>());
				}
				if (dodraw) {
					door_brush->draw(&editor.map, new_tile.get(), &alt);
				} else {
					door_brush->undraw(&editor.map, new_tile.get());
				}
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else if (dodraw) {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				door_brush->draw(&editor.map, new_tile.get(), &alt);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			}
		}

		// Commit changes to map
		batch->addAndCommitAction(std::move(action));

		if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
			// Do borders!
			action = editor.actionQueue->createAction(batch.get());
			for (const auto& borderPos : tilestoborder) {
				Tile* tile = editor.map.getTile(borderPos);
				if (tile) {
					std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
					TileOperations::wallize(new_tile.get(), &editor.map);
					// if(*tile == *new_tile) delete new_tile;
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			}
			batch->addAndCommitAction(std::move(action));
		}

		editor.addBatch(std::move(batch), 2);
	} else {
		std::unique_ptr<Action> action = editor.actionQueue->createAction(ACTION_DRAW);
		for (const auto& drawPos : tilestodraw) {
			auto* location = editor.map.createTileL(drawPos);
			auto* tile = location->get();
			if (tile) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
				if (dodraw) {
					brush->draw(&editor.map, new_tile.get());
				} else {
					brush->undraw(&editor.map, new_tile.get());
				}
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else if (dodraw) {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				brush->draw(&editor.map, new_tile.get());
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			}
		}
		editor.addAction(std::move(action), 2);
	}
}

void DrawOperations::punchGroundToFloorBelow(Editor& editor, const PositionVector& tilestodraw, const PositionVector& tilestoborder) {
	Brush* brush = g_gui.GetCurrentBrush();
	if (!brush || !brush->is<GroundBrush>() || tilestodraw.empty()) {
		return;
	}
	GroundBrush* ground_brush = brush->as<GroundBrush>();
	// Same scope and placement as the normal paint path, on both floors.
	const BorderUpdate::Options border_options = groundBorderOptions(ground_brush);

	const int offset_x = std::clamp(g_settings.getInteger(Config::DRAW_ON_FLOOR_BELOW_OFFSET_X), -1, 1);
	const int offset_y = std::clamp(g_settings.getInteger(Config::DRAW_ON_FLOOR_BELOW_OFFSET_Y), -1, 1);

	PositionVector below_draw;
	below_draw.reserve(tilestodraw.size());
	for (const auto& pos : tilestodraw) {
		if (pos.z < MAP_MAX_LAYER) {
			const Position target(pos.x + offset_x, pos.y + offset_y, pos.z + 1);
			if (target.isValid()) {
				below_draw.push_back(target);
			}
		}
	}
	if (below_draw.empty()) {
		return;
	}

	PositionVector below_border;
	below_border.reserve(tilestoborder.size());
	for (const auto& pos : tilestoborder) {
		if (pos.z < MAP_MAX_LAYER) {
			const Position target(pos.x + offset_x, pos.y + offset_y, pos.z + 1);
			if (target.isValid()) {
				below_border.push_back(target);
			}
		}
	}

	std::unique_ptr<BatchAction> batch = editor.actionQueue->createBatch(ACTION_DRAW);
	std::unique_ptr<Action> action = editor.actionQueue->createAction(batch.get());

	// 1. Draw ground brush on floor below (z + 1)
	for (const auto& drawPos : below_draw) {
		auto* location = editor.map.createTileL(drawPos);
		auto* tile = location->get();
		if (tile) {
			std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
			// A scoped update leaves other brushes' borders; the border pass removes the stale ones.
			if (g_settings.getInteger(Config::USE_AUTOMAGIC) && !border_options.preservesOtherBrushes()) {
				TileOperations::cleanBorders(new_tile.get());
			}
			ground_brush->draw(&editor.map, new_tile.get(), nullptr);
			action->addChange(std::make_unique<Change>(std::move(new_tile)));
		} else {
			std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
			ground_brush->draw(&editor.map, new_tile.get(), nullptr);
			action->addChange(std::make_unique<Change>(std::move(new_tile)));
		}
	}

	const auto borderKey = [](int x, int y, int z) -> int64_t {
		return (static_cast<int64_t>(z & 0xFF) << 48)
			| (static_cast<int64_t>(x & 0xFFFFFF) << 24)
			| (static_cast<int64_t>(y & 0xFFFFFF));
	};

	// 2. Erase ground on current floor (z)
	PositionVector erased_on_current_floor;
	// The ground brush each erased tile had: a scoped border pass still counts it as the owner of
	// the borders it placed (see BorderUpdate::Options::removed_ground_brushes).
	std::unordered_map<int64_t, const GroundBrush*> erased_brushes;
	for (const auto& pos : tilestodraw) {
		if (!pos.isValid()) {
			continue;
		}
		Tile* tile = editor.map.getTile(pos);
		if (!tile || !tile->hasGround()) {
			continue;
		}
		if (const GroundBrush* erased = tile->getGroundBrush()) {
			erased_brushes.emplace(borderKey(pos.x, pos.y, pos.z), erased);
		}
		std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
		if (border_options.clearsAllBordersOfErasedGround(g_settings.getInteger(Config::USE_AUTOMAGIC) != 0)) {
			TileOperations::cleanBorders(new_tile.get());
		}
		new_tile->ground = nullptr;
		action->addChange(std::make_unique<Change>(std::move(new_tile)));
		erased_on_current_floor.push_back(pos);
	}

	// Commit draw/erase changes so borderizing queries updated map state
	batch->addAndCommitAction(std::move(action));

	// 3. Borderize both floors
	if (g_settings.getInteger(Config::USE_AUTOMAGIC)) {
		action = editor.actionQueue->createAction(batch.get());

		// Borders on floor below (z + 1)
		for (const auto& borderPos : below_border) {
			auto* location = editor.map.createTileL(borderPos);
			auto* tile = location->get();
			if (tile) {
				std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(tile, editor.map);
				TileOperations::borderize(new_tile.get(), &editor.map, border_options);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
			} else {
				std::unique_ptr<Tile> new_tile(editor.map.allocator(location));
				TileOperations::borderize(new_tile.get(), &editor.map, border_options);
				if (!new_tile->empty()) {
					action->addChange(std::make_unique<Change>(std::move(new_tile)));
				}
			}
		}

		// Borders around hole on current floor (z)
		std::unordered_set<int64_t> border_seen;

		static constexpr std::array<std::pair<int, int>, 9> offsets = {{
			{ -1, -1 }, { 0, -1 }, { 1, -1 },
			{ -1,  0 }, { 0,  0 }, { 1,  0 },
			{ -1,  1 }, { 0,  1 }, { 1,  1 }
		}};

		// Borderizes a current-floor tile with the brushes erased on it and its 8 neighbours as
		// context, so a scoped pass keeps their borders even where the active brush shares an id.
		const auto borderizeCurrentFloor = [&](Tile* tile, const Position& at) {
			std::array<const GroundBrush*, offsets.size()> removed {};
			std::size_t removed_count = 0;
			for (const auto& [dx, dy] : offsets) {
				const auto it = erased_brushes.find(borderKey(at.x + dx, at.y + dy, at.z));
				if (it == erased_brushes.end()) {
					continue;
				}
				const auto removed_end = removed.begin() + removed_count;
				if (std::find(removed.begin(), removed_end, it->second) == removed_end) {
					removed[removed_count++] = it->second;
				}
			}
			BorderUpdate::Options options = border_options;
			options.removed_ground_brushes = std::span<const GroundBrush* const>(removed.data(), removed_count);
			TileOperations::borderize(tile, &editor.map, options);
		};

		for (const auto& pos : erased_on_current_floor) {
			for (const auto& [dx, dy] : offsets) {
				const int nx = pos.x + dx;
				const int ny = pos.y + dy;
				const int nz = pos.z;
				const Position neighbor_pos(nx, ny, nz);
				if (!neighbor_pos.isValid()) {
					continue;
				}
				const int64_t key = borderKey(nx, ny, nz);
				if (!border_seen.insert(key).second) {
					continue;
				}
				auto* location = editor.map.createTileL(neighbor_pos);
				auto* t = location->get();
				if (t) {
					std::unique_ptr<Tile> new_t = TileOperations::deepCopy(t, editor.map);
					borderizeCurrentFloor(new_t.get(), neighbor_pos);
					action->addChange(std::make_unique<Change>(std::move(new_t)));
				} else {
					std::unique_ptr<Tile> new_t(editor.map.allocator(location));
					borderizeCurrentFloor(new_t.get(), neighbor_pos);
					if (!new_t->empty()) {
						action->addChange(std::make_unique<Change>(std::move(new_t)));
					}
				}
			}
		}

		for (const auto& pos : tilestoborder) {
			if (!pos.isValid()) {
				continue;
			}
			const int64_t key = borderKey(pos.x, pos.y, pos.z);
			if (!border_seen.insert(key).second) {
				continue;
			}
			auto* location = editor.map.createTileL(pos);
			auto* t = location->get();
			if (t) {
				std::unique_ptr<Tile> new_t = TileOperations::deepCopy(t, editor.map);
				borderizeCurrentFloor(new_t.get(), pos);
				action->addChange(std::make_unique<Change>(std::move(new_t)));
			} else {
				std::unique_ptr<Tile> new_t(editor.map.allocator(location));
				borderizeCurrentFloor(new_t.get(), pos);
				if (!new_t->empty()) {
					action->addChange(std::make_unique<Change>(std::move(new_t)));
				}
			}
		}

		batch->addAndCommitAction(std::move(action));
	}

	editor.addBatch(std::move(batch), 2);
}
