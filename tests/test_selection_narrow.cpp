#include "app/application.h"
#include "app/definitions.h"
#include "app/main.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/wall/wall_brush.h"
#include "editor/action_queue.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "editor/operations/selection_narrow.h"
#include "editor/selection.h"
#include "game/creature.h"
#include "game/creatures.h"
#include "game/item.h"
#include "game/items.h"
#include "item_definitions/core/item_definition_fragments.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

// These two symbols live in application.cpp, which is excluded from test links.
Application& wxGetApp() {
	static Application* application = nullptr;
	return *application;
}

void Application::Unload() { }

using SelectionNarrow::EntityGroup;

namespace {

	constexpr int kFloor = 7;

	enum : ServerItemId {
		kGround = 100,
		kBorder = 101,
		kWall = 102,
		kBrushDoor = 103,
		kHangable = 104,
		kTable = 105,
		kCarpet = 106,
		kOther = 107,
		kDoodad = 108,
		kGroundDoodad = 109,
		kWallDecoration = 110,
		kContainer = 111,
	};

	// Injected item definitions, so the selection can be narrowed without loading a client.
	class Items {
	public:
		Items() {
			g_item_definitions.clear();
			Define(kGround, ITEM_GROUP_GROUND, 0, &ground_brush);
			Define(kBorder, ITEM_GROUP_NONE, flagMask(ItemFlag::IsBorder));
			Define(kWall, ITEM_GROUP_NONE, flagMask(ItemFlag::IsWall), &wall_brush);
			// A door of a wall brush: IsWall + IsBrushDoor, but not ITEM_TYPE_DOOR.
			Define(kBrushDoor, ITEM_GROUP_NONE, flagMask(ItemFlag::IsWall) | flagMask(ItemFlag::IsBrushDoor), &wall_brush);
			Define(kHangable, ITEM_GROUP_NONE, flagMask(ItemFlag::IsHangable));
			Define(kTable, ITEM_GROUP_NONE, flagMask(ItemFlag::IsTable));
			// Client data marks carpets as clip items (AlwaysOnBottom, top order 1), which
			// Item::isBorderLayer() also reports: they must still land in Carpets.
			Define(kCarpet, ITEM_GROUP_NONE, flagMask(ItemFlag::IsCarpet) | flagMask(ItemFlag::AlwaysOnBottom), nullptr, nullptr, 1);
			Define(kOther, ITEM_GROUP_NONE, 0);
			Define(kDoodad, ITEM_GROUP_NONE, 0, nullptr, &doodad_brush);
			// A ground-group item placed by a doodad brush (e.g. a stone floor doodad).
			Define(kGroundDoodad, ITEM_GROUP_GROUND, 0, nullptr, &doodad_brush);
			Define(kWallDecoration, ITEM_GROUP_NONE, flagMask(ItemFlag::IsWall), &decoration_brush);
			Define(kContainer, ITEM_GROUP_CONTAINER, 0, nullptr, nullptr, 0, ITEM_TYPE_CONTAINER);
		}
		~Items() {
			g_item_definitions.clear();
		}

	private:
		void Define(ServerItemId id, ItemGroup_t group, uint64_t flags, Brush* brush = nullptr, Brush* doodad = nullptr, int top_order = 0, ItemTypes_t type = ITEM_TYPE_NONE) {
			ResolvedItemDefinitionRow row;
			row.always_on_top_order = top_order;
			row.server_id = id;
			row.client_id = id;
			row.group = group;
			row.type = type;
			row.flags = flags;
			row.name = std::to_string(id);
			g_item_definitions.append(std::move(row));
			if (brush || doodad) {
				ItemEditorData editor_data;
				editor_data.brush = brush;
				editor_data.doodad_brush = doodad;
				g_item_definitions.setEditorData(id, editor_data);
			}
		}

		GroundBrush ground_brush;
		WallBrush wall_brush;
		WallDecorationBrush decoration_brush;
		DoodadBrush doodad_brush;
	};

	void Put(Tile& tile, ServerItemId id) {
		tile.addItem(std::make_unique<Item>(id, 0));
	}

	bool ItemSelected(const Tile& tile, ServerItemId id) {
		if (tile.ground && tile.ground->getID() == id) {
			return tile.ground->isSelected();
		}
		for (const auto& item : tile.items) {
			if (item->getID() == id) {
				return item->isSelected();
			}
		}
		FAIL("item not on tile");
		return false;
	}

	int SelectedCount(const Tile& tile) {
		int count = (tile.ground && tile.ground->isSelected()) ? 1 : 0;
		for (const auto& item : tile.items) {
			count += item->isSelected() ? 1 : 0;
		}
		count += (tile.creature && tile.creature->isSelected()) ? 1 : 0;
		return count;
	}

	// Ground, a border directly above it, then one item of every other kind, all selected.
	std::unique_ptr<Tile> FullTile() {
		auto tile = std::make_unique<Tile>(10, 10, kFloor);
		for (const ServerItemId id : { kGround, kBorder, kWall, kBrushDoor, kHangable, kTable, kCarpet, kOther, kDoodad, kWallDecoration, kContainer }) {
			Put(*tile, id);
		}
		TileOperations::select(tile.get());
		return tile;
	}

} // namespace

TEST_CASE("NarrowTile keeps exactly one group", "[selection_narrow]") {
	Items items;
	const struct {
		EntityGroup group;
		ServerItemId kept;
	} cases[] = {
		{ EntityGroup::Wall, kWall },
		{ EntityGroup::Door, kBrushDoor },
		{ EntityGroup::WallDecoration, kWallDecoration },
		{ EntityGroup::Table, kTable },
		{ EntityGroup::Carpet, kCarpet },
		{ EntityGroup::OtherItem, kOther },
		{ EntityGroup::Doodad, kDoodad },
		{ EntityGroup::Border, kBorder },
		{ EntityGroup::Container, kContainer },
	};
	for (const auto& test : cases) {
		auto tile = FullTile();
		SelectionNarrow::NarrowTile(*tile, test.group, false);
		INFO(std::string(SelectionNarrow::EntityGroupLabel(test.group)));
		if (test.group == EntityGroup::WallDecoration) {
			// The hangable item is a wall decoration too.
			REQUIRE(SelectedCount(*tile) == 2);
			REQUIRE(ItemSelected(*tile, kHangable));
		} else {
			REQUIRE(SelectedCount(*tile) == 1);
		}
		REQUIRE(ItemSelected(*tile, test.kept));
	}
}

TEST_CASE("Keep only Ground follows BORDER_IS_GROUND for the border above the ground", "[selection_narrow]") {
	Items items;
	auto with_setting = FullTile();
	SelectionNarrow::NarrowTile(*with_setting, EntityGroup::Ground, true);
	REQUIRE(ItemSelected(*with_setting, kGround));
	REQUIRE(ItemSelected(*with_setting, kBorder));
	REQUIRE(SelectedCount(*with_setting) == 2);

	auto without_setting = FullTile();
	SelectionNarrow::NarrowTile(*without_setting, EntityGroup::Ground, false);
	REQUIRE(ItemSelected(*without_setting, kGround));
	REQUIRE_FALSE(ItemSelected(*without_setting, kBorder));
	REQUIRE(SelectedCount(*without_setting) == 1);
}

TEST_CASE("NarrowTile never selects anything new", "[selection_narrow]") {
	Items items;
	Tile tile(10, 10, kFloor);
	Put(tile, kGround);
	Put(tile, kWall);
	Put(tile, kTable);
	for (const auto& item : tile.items) {
		if (item->getID() == kWall) {
			item->select(); // only the wall
		}
	}

	SelectionNarrow::NarrowTile(tile, EntityGroup::Ground, true);
	REQUIRE(SelectedCount(tile) == 0);

	const auto effect = SelectionNarrow::InspectTile(tile, EntityGroup::Table, false);
	REQUIRE_FALSE(effect.keeps_any);
	REQUIRE_FALSE(effect.drops_any);
}

TEST_CASE("a doodad in the ground slot is a doodad, not ground", "[selection_narrow]") {
	Items items;
	Tile tile(10, 10, kFloor);
	Put(tile, kGroundDoodad);
	REQUIRE(tile.ground);
	TileOperations::select(&tile);

	REQUIRE(SelectionNarrow::InspectTile(tile, EntityGroup::Doodad, false).keeps_any);
	SelectionNarrow::NarrowTile(tile, EntityGroup::Ground, false);
	REQUIRE_FALSE(tile.ground->isSelected());
}

TEST_CASE("creatures form their own group", "[selection_narrow]") {
	Items items;
	CreatureType type;
	auto tile = FullTile();
	tile->creature = std::make_unique<Creature>(&type);
	tile->creature->select();

	BaseMap scratch_map;
	auto creature_only = TileOperations::deepCopy(tile.get(), scratch_map);
	SelectionNarrow::NarrowTile(*creature_only, EntityGroup::Creature, false);
	REQUIRE(SelectedCount(*creature_only) == 1);
	REQUIRE(creature_only->creature->isSelected());

	SelectionNarrow::NarrowTile(*tile, EntityGroup::Wall, false);
	REQUIRE_FALSE(tile->creature->isSelected());
}

TEST_CASE("Apply narrows the editor selection in one undoable step", "[selection_narrow]") {
	Items items;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* walled = editor.map.createTile(10, 10, kFloor);
	Put(*walled, kGround);
	Put(*walled, kWall);
	Tile* plain = editor.map.createTile(11, 10, kFloor);
	Put(*plain, kGround);
	Put(*plain, kTable);
	// Direct selection outside a session, as in test_universal_rotator: the selection set
	// is filled immediately, without committing an ACTION_SELECT through the action queue.
	editor.selection.add(walled);
	editor.selection.add(plain);
	REQUIRE(editor.selection.size() == 2);
	const bool changed_before = editor.map.hasChanged();

	SECTION("Keep only Walls drops the tile without a wall and keeps only the wall") {
		SelectionNarrow::Apply(editor, EntityGroup::Wall);
		REQUIRE(editor.selection.size() == 1);
		const Tile* tile = editor.map.getTile(10, 10, kFloor);
		REQUIRE(tile->isSelected());
		REQUIRE(ItemSelected(*tile, kWall));
		REQUIRE_FALSE(ItemSelected(*tile, kGround));
		REQUIRE(editor.map.hasChanged() == changed_before);

		editor.actionQueue->undo();
		REQUIRE(editor.selection.size() == 2);
		REQUIRE(ItemSelected(*editor.map.getTile(10, 10, kFloor), kGround));
		REQUIRE(ItemSelected(*editor.map.getTile(11, 10, kFloor), kTable));
	}

	SECTION("a group missing from the selection leaves it unchanged and adds no undo step") {
		const bool could_undo = editor.actionQueue->canUndo();
		SelectionNarrow::Apply(editor, EntityGroup::Door);
		REQUIRE(editor.selection.size() == 2);
		REQUIRE(ItemSelected(*editor.map.getTile(11, 10, kFloor), kTable));
		REQUIRE(editor.actionQueue->canUndo() == could_undo);
	}
}
