// Tile Properties inspector, several tiles: edits, deletes and selections through
// InspectorTargets on a real map with an action queue. Linked into the test_magic_wand_plan
// full-editor binary (see CMakeLists.txt), so it defines no wxGetApp of its own.
#include "app/main.h"
#include "editor/action_queue.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "game/item.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"
#include "editor/operations/inspector_targets.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

namespace {

	constexpr ServerItemId kGround = 4100;
	constexpr ServerItemId kTorch = 4101;
	constexpr ServerItemId kCoin = 4102;

	struct InspectorItems {
		InspectorItems() {
			g_item_definitions.clear();
			Add(kGround, ITEM_GROUP_GROUND, 0);
			Add(kTorch, ITEM_GROUP_NONE, 0);
			Add(kCoin, ITEM_GROUP_NONE, flagMask(ItemFlag::Stackable));
		}
		~InspectorItems() {
			g_item_definitions.clear();
		}
		static void Add(ServerItemId id, ItemGroup_t group, uint64_t flags) {
			ResolvedItemDefinitionRow row;
			row.server_id = id;
			row.client_id = static_cast<uint16_t>(id);
			row.group = group;
			row.flags = flags;
			g_item_definitions.append(std::move(row));
		}
	};

	Item* AddItem(Tile* tile, ServerItemId id) {
		auto item = std::make_unique<Item>(id, 0);
		Item* raw = item.get();
		tile->addItem(std::move(item));
		return raw;
	}

} // namespace

TEST_CASE("inspector edits every place of a kind in one undoable action", "[inspector_targets]") {
	InspectorItems items;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* a = editor.map.createTile(10, 10, 7);
	a->ground = std::make_unique<Item>(kGround, 0);
	AddItem(a, kCoin);
	AddItem(a, kTorch); // stack row 2 (ground is row 0)
	Tile* b = editor.map.createTile(11, 10, 7);
	AddItem(b, kTorch); // stack row 0, no ground

	const std::vector<InspectorItemTarget> torches {
		{ Position(10, 10, 7), 2, kTorch },
		{ Position(11, 10, 7), 0, kTorch },
	};
	REQUIRE(InspectorTargets::Apply(editor, torches, [](Item& item) {
		item.setActionID(2000);
		return true;
	}));
	CHECK(InspectorTargets::Resolve(editor.map.getTile(10, 10, 7), torches[0])->getActionID() == 2000);
	CHECK(InspectorTargets::Resolve(editor.map.getTile(11, 10, 7), torches[1])->getActionID() == 2000);
	// The coin on the same tile is not a target.
	CHECK(editor.map.getTile(10, 10, 7)->items.front()->getActionID() == 0);

	editor.actionQueue->undo(); // one step restores both tiles
	CHECK(InspectorTargets::Resolve(editor.map.getTile(10, 10, 7), torches[0])->getActionID() == 0);
	CHECK(InspectorTargets::Resolve(editor.map.getTile(11, 10, 7), torches[1])->getActionID() == 0);
}

TEST_CASE("inspector skips a target whose row now holds another item", "[inspector_targets]") {
	InspectorItems items;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* a = editor.map.createTile(10, 10, 7);
	AddItem(a, kCoin);
	const InspectorItemTarget stale { Position(10, 10, 7), 0, kTorch };
	CHECK(InspectorTargets::Resolve(a, stale) == nullptr);
	CHECK_FALSE(InspectorTargets::Apply(editor, std::vector { stale }, [](Item& item) {
		item.setActionID(2000);
		return true;
	}));
	CHECK_FALSE(editor.actionQueue->canUndo());
	CHECK(a->items.front()->getActionID() == 0);
}

TEST_CASE("inspector target without a stack row names nothing", "[inspector_targets]") {
	InspectorItems items;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* a = editor.map.createTile(10, 10, 7);
	AddItem(a, kTorch);
	// A default target has no row (it used to default to the sentinel -1).
	InspectorItemTarget unset;
	unset.position = Position(10, 10, 7);
	unset.id = kTorch;
	CHECK_FALSE(unset.stack_row.has_value());
	CHECK(InspectorTargets::Resolve(a, unset) == nullptr);
	CHECK_FALSE(InspectorTargets::Delete(editor, std::vector { unset }));
	CHECK(a->items.size() == 1);
}

TEST_CASE("inspector deletes a kind from every place and keeps the rest", "[inspector_targets]") {
	InspectorItems items;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* a = editor.map.createTile(10, 10, 7);
	AddItem(a, kTorch); // row 0
	AddItem(a, kCoin); // row 1
	AddItem(a, kTorch); // row 2
	Tile* b = editor.map.createTile(11, 10, 7);
	AddItem(b, kTorch);

	const std::vector<InspectorItemTarget> torches {
		{ Position(10, 10, 7), 0, kTorch },
		{ Position(10, 10, 7), 2, kTorch },
		{ Position(11, 10, 7), 0, kTorch },
	};
	REQUIRE(InspectorTargets::Delete(editor, torches));
	Tile* after_a = editor.map.getTile(10, 10, 7);
	REQUIRE(after_a->items.size() == 1);
	CHECK(after_a->items.front()->getID() == kCoin);
	CHECK(editor.map.getTile(11, 10, 7)->items.empty());

	editor.actionQueue->undo();
	CHECK(editor.map.getTile(10, 10, 7)->items.size() == 3);
	CHECK(editor.map.getTile(11, 10, 7)->items.size() == 1);
}

TEST_CASE("inspector selects exactly the places of a kind", "[inspector_targets]") {
	InspectorItems items;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* a = editor.map.createTile(10, 10, 7);
	Item* coin = AddItem(a, kCoin);
	AddItem(a, kTorch);
	Tile* b = editor.map.createTile(11, 10, 7);
	AddItem(b, kTorch);
	editor.selection.start();
	editor.selection.add(a, coin);
	editor.selection.finish();

	InspectorTargets::Select(editor, std::vector<InspectorItemTarget> {
		{ Position(10, 10, 7), 1, kTorch },
		{ Position(11, 10, 7), 0, kTorch },
	});
	// A selection session swaps tiles for copies, so the items are looked up again.
	CHECK(editor.selection.size() == 2);
	Tile* after_a = editor.map.getTile(10, 10, 7);
	Tile* after_b = editor.map.getTile(11, 10, 7);
	CHECK(after_a->items[1]->isSelected());
	CHECK(after_b->items[0]->isSelected());
	CHECK_FALSE(after_a->items[0]->isSelected());
}
