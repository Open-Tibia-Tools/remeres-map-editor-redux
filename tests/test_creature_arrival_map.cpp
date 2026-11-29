// A creature brought onto a tile by a paste or a move (TileOperations::placeArrivingCreature) follows
// the creature brush's placement rules (#1173), on real tiles. Linked into test_magic_wand_plan.
#include "app/main.h"
#include "app/settings.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "game/creature.h"
#include "game/creatures.h"
#include "game/spawn.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

namespace {

	// Restores "Place spawn with creature" after the case.
	struct AutoSpawnSetting {
		explicit AutoSpawnSetting(bool value) :
			saved(g_settings.getBoolean(Config::AUTO_CREATE_SPAWN)) {
			g_settings.setInteger(Config::AUTO_CREATE_SPAWN, value ? 1 : 0);
		}
		~AutoSpawnSetting() {
			g_settings.setInteger(Config::AUTO_CREATE_SPAWN, saved ? 1 : 0);
		}
		bool saved;
	};

	Tile* TileWith(Map& map, CreatureType* type, int x = 10, int y = 10) {
		Tile* tile = map.createTile(x, y, 7);
		tile->creature = std::make_unique<Creature>(type);
		return tile;
	}

} // namespace

TEST_CASE("a pasted or moved creature follows the placement rules on a map", "[creature_placement]") {
	CreatureType* monster = g_creatures.addMissingCreatureType("arrival test monster", false);
	CreatureType* npc = g_creatures.addMissingCreatureType("arrival test npc", true);
	REQUIRE(monster);
	REQUIRE(npc);
	CopyBuffer copybuffer;
	MapVersion version;
	Editor editor(copybuffer, version);
	const std::vector<TileOperations::ArrivingSpawn> none;

	SECTION("outside every spawn with auto spawn on: kept with a radius-1 spawn") {
		AutoSpawnSetting setting(true);
		Tile* tile = TileWith(editor.map, monster);
		CHECK(TileOperations::placeArrivingCreature(tile, none) == CreaturePlacement::Result::Allowed);
		CHECK(tile->creature);
		REQUIRE(tile->spawn);
		CHECK(tile->spawn->getSize() == 1);
	}

	SECTION("outside every spawn with auto spawn off: left out") {
		AutoSpawnSetting setting(false);
		Tile* tile = TileWith(editor.map, monster);
		CHECK(TileOperations::placeArrivingCreature(tile, none) == CreaturePlacement::Result::NoSpawn);
		CHECK_FALSE(tile->creature);
		CHECK_FALSE(tile->spawn);
	}

	SECTION("a spawn arriving in the same paste covers it") {
		AutoSpawnSetting setting(false);
		Tile* tile = TileWith(editor.map, monster);
		const std::vector<TileOperations::ArrivingSpawn> arriving { { Position(12, 11, 7), 2 } };
		CHECK(TileOperations::placeArrivingCreature(tile, arriving) == CreaturePlacement::Result::Allowed);
		CHECK(tile->creature);
		CHECK_FALSE(tile->spawn); // no extra spawn when one already reaches it
	}

	SECTION("a spawn on another floor does not cover it") {
		AutoSpawnSetting setting(false);
		Tile* tile = TileWith(editor.map, monster);
		const std::vector<TileOperations::ArrivingSpawn> arriving { { Position(10, 10, 6), 5 } };
		CHECK(TileOperations::placeArrivingCreature(tile, arriving) == CreaturePlacement::Result::NoSpawn);
		CHECK_FALSE(tile->creature);
	}

	SECTION("monsters are left out of protection zones, NPCs are kept") {
		AutoSpawnSetting setting(true);
		Tile* monster_tile = TileWith(editor.map, monster, 10, 10);
		monster_tile->setMapFlags(TILESTATE_PROTECTIONZONE);
		CHECK(TileOperations::placeArrivingCreature(monster_tile, none) == CreaturePlacement::Result::MonsterInProtectionZone);
		CHECK_FALSE(monster_tile->creature);

		Tile* npc_tile = TileWith(editor.map, npc, 20, 20);
		npc_tile->setMapFlags(TILESTATE_PROTECTIONZONE);
		CHECK(TileOperations::placeArrivingCreature(npc_tile, none) == CreaturePlacement::Result::Allowed);
		CHECK(npc_tile->creature);
	}

	SECTION("a tile without a creature is left alone") {
		Tile* tile = editor.map.createTile(30, 30, 7);
		CHECK(TileOperations::placeArrivingCreature(tile, none) == CreaturePlacement::Result::Allowed);
		CHECK_FALSE(tile->spawn);
	}
}
