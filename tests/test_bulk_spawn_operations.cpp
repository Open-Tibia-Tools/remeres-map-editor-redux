#include "app/application.h"
#include "app/settings.h"
#include "editor/action_queue.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "editor/operations/bulk_spawn_operations.h"
#include "game/creature.h"
#include "game/creatures.h"
#include "game/item.h"
#include "game/materials.h"
#include "game/spawn.h"
#include "map/map.h"
#include "map/tile.h"
#include "item_definitions/core/item_definition_store.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

Application& wxGetApp()
{
	static Application* application = nullptr;
	return *application;
}

void Application::Unload() { }

namespace {

	struct ScopedEditorEnv {
		ScopedEditorEnv()
		{
			g_settings.setDefaults();
			g_item_definitions.clear();
			g_creatures.clear();
			g_materials.clear();
		}
		~ScopedEditorEnv()
		{
			g_materials.clear();
			g_creatures.clear();
			g_item_definitions.clear();
		}
	};

} // namespace

TEST_CASE("SummarizeSelectedSpawnsAndCreatures distinguishes selected spawns, monsters, and NPCs", "[bulk_spawn]")
{
	ScopedEditorEnv env;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	CreatureType* monster_type = g_creatures.addCreatureType("Rat", /*isNpc=*/false, Outfit {});
	CreatureType* npc_type = g_creatures.addCreatureType("Sam", /*isNpc=*/true, Outfit {});

	Tile* t1 = editor.map.createTile(10, 10, 7);
	t1->spawn = std::make_unique<Spawn>(2);
	editor.map.addSpawn(t1);
	auto m1 = std::make_unique<Creature>(monster_type);
	m1->setSpawnTime(60);
	t1->creature = std::move(m1);

	Tile* t2 = editor.map.createTile(20, 20, 7);
	t2->spawn = std::make_unique<Spawn>(5);
	editor.map.addSpawn(t2);
	auto m2 = std::make_unique<Creature>(monster_type);
	m2->setSpawnTime(60);
	t2->creature = std::move(m2);

	Tile* t3 = editor.map.createTile(30, 30, 7);
	auto npc = std::make_unique<Creature>(npc_type);
	npc->setSpawnTime(99);
	t3->creature = std::move(npc);

	Tile* t4_only_item_selected = editor.map.createTile(40, 40, 7);
	t4_only_item_selected->spawn = std::make_unique<Spawn>(7);
	editor.map.addSpawn(t4_only_item_selected);
	t4_only_item_selected->creature = std::make_unique<Creature>(monster_type);
	t4_only_item_selected->creature->setSpawnTime(150);
	auto rock = std::make_unique<Item>(1234, 0);
	Item* p_rock = rock.get();
	t4_only_item_selected->addItem(std::move(rock));

	// Box-style tile selection on t1, t2 selects both spawn and monster per tile;
	// creature-only selection on t3 (NPC) must be ignored for monster counts;
	// item-only selection on t4 must ignore its unselected spawn and monster.
	editor.selection.start();
	editor.selection.add(t1);
	editor.selection.add(t2);
	editor.selection.add(t3, t3->creature.get());
	editor.selection.add(t4_only_item_selected, p_rock);
	editor.selection.finish();

	const auto summary = EditorOperations::SummarizeSelectedSpawnsAndCreatures(editor.selection.getTiles());
	REQUIRE(summary.spawn_count == 2);
	REQUIRE(summary.monster_count == 2); // NPC and unselected monster excluded!
	REQUIRE_FALSE(summary.common_spawn_size.has_value());
	REQUIRE(summary.initial_spawn_size == 2);
	REQUIRE(summary.common_monster_spawntime == 60);
	REQUIRE(summary.initial_monster_spawntime == 60);
}

TEST_CASE("ApplyBulkSpawnSize updates selected spawns with map spawn coverage and supports undo/redo", "[bulk_spawn]")
{
	ScopedEditorEnv env;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	Tile* t1 = editor.map.createTile(50, 50, 7);
	t1->spawn = std::make_unique<Spawn>(1);
	editor.map.addSpawn(t1);

	Tile* t2 = editor.map.createTile(60, 60, 7);
	t2->spawn = std::make_unique<Spawn>(3);
	editor.map.addSpawn(t2);

	// Unselected spawn must stay untouched.
	Tile* t_unselected = editor.map.createTile(70, 70, 7);
	t_unselected->spawn = std::make_unique<Spawn>(2);
	editor.map.addSpawn(t_unselected);

	editor.selection.start();
	editor.selection.add(t1, t1->spawn.get());
	editor.selection.add(t2, t2->spawn.get());
	editor.selection.finish();

	// Radius 3 -> only t1 changes (t2 is already 3 -> skipped!)
	REQUIRE(EditorOperations::ApplyBulkSpawnSize(editor, 3, /*max_radius=*/30) == 1);
	REQUIRE(editor.map.getTile(50, 50, 7)->spawn->getSize() == 3);
	REQUIRE(editor.map.getTile(60, 60, 7)->spawn->getSize() == 3);
	REQUIRE(editor.map.getTile(70, 70, 7)->spawn->getSize() == 2);
	REQUIRE(editor.map.getTileL(Position(53, 53, 7))->getSpawnCount() == 1);

	// Apply clamped radius 999 with max_radius=10 -> clamped to 10.
	REQUIRE(EditorOperations::ApplyBulkSpawnSize(editor, 999, /*max_radius=*/10) == 2);
	REQUIRE(editor.map.getTile(50, 50, 7)->spawn->getSize() == 10);
	REQUIRE(editor.map.getTile(60, 60, 7)->spawn->getSize() == 10);
	REQUIRE(editor.map.getTileL(Position(60, 60, 7))->getSpawnCount() >= 2);
	REQUIRE(editor.map.getTileL(Position(40, 40, 7))->getSpawnCount() == 1);

	// Calling again with same target creates no undo action and returns 0.
	const size_t idx_before_noop = editor.actionQueue->getCurrentIndex();
	REQUIRE(EditorOperations::ApplyBulkSpawnSize(editor, 10, /*max_radius=*/10) == 0);
	REQUIRE(editor.actionQueue->getCurrentIndex() == idx_before_noop);

	// Undo restores radius 3 (so (40,40,7) is no longer covered) and Redo restores radius 10.
	editor.actionQueue->undo();
	REQUIRE(editor.map.getTile(50, 50, 7)->spawn->getSize() == 3);
	REQUIRE(editor.map.getTile(60, 60, 7)->spawn->getSize() == 3);
	REQUIRE(editor.map.getTileL(Position(40, 40, 7))->getSpawnCount() == 0);

	editor.actionQueue->redo();
	REQUIRE(editor.map.getTile(50, 50, 7)->spawn->getSize() == 10);
	REQUIRE(editor.map.getTile(60, 60, 7)->spawn->getSize() == 10);
	REQUIRE(editor.map.getTileL(Position(40, 40, 7))->getSpawnCount() == 1);
}

TEST_CASE("ApplyBulkMonsterSpawnTimer updates monsters only, clamps bounds, and supports undo/redo", "[bulk_spawn]")
{
	ScopedEditorEnv env;
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);

	CreatureType* monster_type = g_creatures.addCreatureType("Dragon", /*isNpc=*/false, Outfit {});
	CreatureType* npc_type = g_creatures.addCreatureType("Frodo", /*isNpc=*/true, Outfit {});

	Tile* t1 = editor.map.createTile(12, 12, 7);
	t1->creature = std::make_unique<Creature>(monster_type);
	t1->creature->setSpawnTime(60);

	Tile* t2 = editor.map.createTile(13, 12, 7);
	t2->creature = std::make_unique<Creature>(monster_type);
	t2->creature->setSpawnTime(120);

	Tile* t_npc = editor.map.createTile(14, 12, 7);
	t_npc->creature = std::make_unique<Creature>(npc_type);
	t_npc->creature->setSpawnTime(30);

	Tile* t_unselected = editor.map.createTile(15, 12, 7);
	t_unselected->creature = std::make_unique<Creature>(monster_type);
	t_unselected->creature->setSpawnTime(45);

	editor.selection.start();
	editor.selection.add(t1, t1->creature.get());
	editor.selection.add(t2, t2->creature.get());
	editor.selection.add(t_npc, t_npc->creature.get());
	editor.selection.finish();

	// Both selected monsters get updated to 180; selected NPC and unselected monster stay unchanged.
	REQUIRE(EditorOperations::ApplyBulkMonsterSpawnTimer(editor, 180) == 2);
	REQUIRE(editor.map.getTile(12, 12, 7)->creature->getSpawnTime() == 180);
	REQUIRE(editor.map.getTile(13, 12, 7)->creature->getSpawnTime() == 180);
	REQUIRE(editor.map.getTile(14, 12, 7)->creature->getSpawnTime() == 30);
	REQUIRE(editor.map.getTile(15, 12, 7)->creature->getSpawnTime() == 45);

	// Clamping check (< 1 and > 86400)
	REQUIRE(EditorOperations::ApplyBulkMonsterSpawnTimer(editor, 0) == 2);
	REQUIRE(editor.map.getTile(12, 12, 7)->creature->getSpawnTime() == 1);
	REQUIRE(EditorOperations::ApplyBulkMonsterSpawnTimer(editor, 200000) == 2);
	REQUIRE(editor.map.getTile(12, 12, 7)->creature->getSpawnTime() == 86400);

	// Undo returns to 1, Undo again returns to 180, Redo restores 1.
	editor.actionQueue->undo();
	REQUIRE(editor.map.getTile(12, 12, 7)->creature->getSpawnTime() == 1);
	editor.actionQueue->undo();
	REQUIRE(editor.map.getTile(12, 12, 7)->creature->getSpawnTime() == 180);
	editor.actionQueue->undo();
	REQUIRE(editor.map.getTile(12, 12, 7)->creature->getSpawnTime() == 60);
	REQUIRE(editor.map.getTile(13, 12, 7)->creature->getSpawnTime() == 120);
}
