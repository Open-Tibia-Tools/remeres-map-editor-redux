//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "editor/operations/selection_narrow.h"

#include "app/settings.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/wall/wall_brush.h"
#include "editor/action.h"
#include "editor/action_queue.h"
#include "editor/editor.h"
#include "editor/operations/search_progress.h"
#include "editor/selection.h"
#include "game/creature.h"
#include "game/item.h"
#include "game/spawn.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"
#include "ui/gui.h"

#include <format>
#include <memory>
#include <string_view>
#include <vector>

namespace {

	using SelectionNarrow::EntityGroup;

	// Calls on_drop for every selected entity of `tile` that narrowing to `group` deselects, and
	// returns whether any selected entity stays.
	template <typename OnDrop>
	bool visitSelection(const Tile& tile, EntityGroup group, bool border_is_ground, OnDrop&& on_drop) {
		bool keeps_any = false;
		const auto judge = [&](auto& entity, bool keep) {
			if (keep) {
				keeps_any = true;
			} else {
				on_drop(entity);
			}
		};

		if (tile.ground && tile.ground->isSelected()) {
			const EntityGroup item_group = SelectionNarrow::ClassifyItem(SelectionNarrow::CollectItemTraits(*tile.ground, true));
			judge(*tile.ground, SelectionNarrow::KeepsItem(group, item_group, false, border_is_ground));
		}
		// The border-layer run directly above the ground: what selecting a ground also selects.
		bool in_ground_border_run = true;
		for (const auto& item : tile.items) {
			in_ground_border_run = in_ground_border_run && item->isBorderLayer();
			if (!item->isSelected()) {
				continue;
			}
			const EntityGroup item_group = SelectionNarrow::ClassifyItem(SelectionNarrow::CollectItemTraits(*item, false));
			judge(*item, SelectionNarrow::KeepsItem(group, item_group, in_ground_border_run, border_is_ground));
		}
		if (tile.creature && tile.creature->isSelected()) {
			judge(*tile.creature, group == EntityGroup::Creature);
		}
		if (tile.spawn && tile.spawn->isSelected()) {
			judge(*tile.spawn, group == EntityGroup::Spawn);
		}
		return keeps_any;
	}

	bool borderIsGround() {
		return g_settings.getInteger(Config::BORDER_IS_GROUND) != 0;
	}

	constexpr std::string_view kTitle = "Keep only";

} // namespace

SelectionNarrow::ItemTraits SelectionNarrow::CollectItemTraits(const Item& item, bool in_ground_slot) {
	ItemTraits traits;
	traits.in_ground_slot = in_ground_slot;
	traits.has_ground_brush = item.getGroundBrush() != nullptr;
	traits.border_layer = item.isBorderLayer();
	traits.wall = item.isWall();
	if (traits.wall) {
		const WallBrush* wall_brush = item.getWallBrush();
		traits.wall_decoration_brush = wall_brush && wall_brush->is<WallDecorationBrush>();
	}
	traits.hangable = item.isHangable();
	traits.door = item.isDoor() || item.isBrushDoor();
	traits.carpet = item.isCarpet();
	traits.table = item.isTable();
	const Brush* doodad_brush = item.getDoodadBrush();
	traits.doodad_brush = doodad_brush && doodad_brush->is<DoodadBrush>();
	traits.container = item.getDefinition().isContainer();
	return traits;
}

SelectionNarrow::TileEffect SelectionNarrow::InspectTile(const Tile& tile, EntityGroup group, bool border_is_ground) {
	TileEffect effect;
	effect.keeps_any = visitSelection(tile, group, border_is_ground, [&effect](const auto&) { effect.drops_any = true; });
	return effect;
}

void SelectionNarrow::NarrowTile(Tile& tile, EntityGroup group, bool border_is_ground) {
	// Collected first: deselecting while classifying would end the border run early.
	std::vector<Item*> items;
	bool drop_creature = false;
	bool drop_spawn = false;
	visitSelection(tile, group, border_is_ground, [&](auto& entity) {
		using Entity = std::remove_cvref_t<decltype(entity)>;
		if constexpr (std::is_same_v<Entity, Creature>) {
			drop_creature = true;
		} else if constexpr (std::is_same_v<Entity, Spawn>) {
			drop_spawn = true;
		} else {
			items.push_back(&entity);
		}
	});
	for (Item* item : items) {
		item->deselect();
	}
	if (drop_creature) {
		tile.creature->deselect();
	}
	if (drop_spawn) {
		tile.spawn->deselect();
	}
}

void SelectionNarrow::Apply(Editor& editor, EntityGroup group) {
	if (editor.selection.isBusy() || editor.selection.size() == 0) {
		return;
	}
	const std::string_view label = EntityGroupLabel(group);
	if (editor.live_manager.IsClient()) {
		// A live client cannot commit selection actions (Selection::commitPreparedAction).
		g_gui.SetStatusText(wxstr(std::format("{} {}: not available on a live client.", kTitle, label)));
		return;
	}
	const bool border_is_ground = borderIsGround();

	// Positions, not Tile*: the progress bar pumps events, and on a live server a remote edit
	// dispatched during a pump can swap or destroy the selected tiles.
	std::vector<Position> selected;
	selected.reserve(editor.selection.size());
	for (Tile* tile : editor.selection) {
		if (tile) {
			selected.push_back(tile->getPosition());
		}
	}

	SearchProgress progress(true, std::string(kTitle));
	const auto cancelled = [&] {
		g_gui.SetStatusText(wxstr(std::format("{} {} cancelled, selection unchanged.", kTitle, label)));
	};

	// Pass 1 (read-only): which tiles change, and does anything of the group stay at all.
	std::vector<Position> to_narrow;
	bool keeps_any = false;
	for (size_t index = 0; index < selected.size(); ++index) {
		if ((index % 256) == 0 && !progress.Tick("Checking selection...", index, selected.size())) {
			cancelled();
			return;
		}
		const Tile* tile = editor.map.getTile(selected[index]);
		if (!tile) {
			continue;
		}
		const TileEffect effect = InspectTile(*tile, group, border_is_ground);
		keeps_any = keeps_any || effect.keeps_any;
		if (effect.drops_any) {
			to_narrow.push_back(selected[index]);
		}
	}

	if (!keeps_any) {
		progress.Finish();
		g_gui.SetStatusText(wxstr(std::format("{} {}: nothing in the selection, selection unchanged.", kTitle, label)));
		return;
	}
	if (to_narrow.empty()) {
		progress.Finish();
		g_gui.SetStatusText(wxstr(std::format("{} {}: the selection already holds only {}.", kTitle, label, label)));
		return;
	}

	// Pass 2: copy and narrow only the tiles that change.
	std::unique_ptr<Action> action = editor.actionQueue->createAction(ACTION_SELECT);
	for (size_t index = 0; index < to_narrow.size(); ++index) {
		if ((index % 256) == 0 && !progress.Tick("Narrowing selection...", index, to_narrow.size())) {
			cancelled();
			return;
		}
		Tile* tile = editor.map.getTile(to_narrow[index]);
		if (!tile) {
			continue;
		}
		std::unique_ptr<Tile> copy = TileOperations::deepCopy(tile, editor.map);
		NarrowTile(*copy, group, border_is_ground);
		if (!TileOperations::sameSelection(*tile, *copy)) {
			action->addChange(std::make_unique<Change>(std::move(copy)));
		}
	}

	progress.Finish();
	const size_t changed_tiles = action->size();
	editor.selection.commitPreparedAction(std::move(action));
	editor.selection.updateSelectionCount();
	g_gui.SetStatusText(wxstr(std::format("{} {}: narrowed {} tile(s).", kTitle, label, changed_tiles)));
}
