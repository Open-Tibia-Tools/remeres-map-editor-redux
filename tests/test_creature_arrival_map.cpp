// A creature brought onto a tile by a paste or a move follows the creature brush's placement rules
// (#1173), on real tiles and through the real CopyOperations::paste / SelectionOperations::moveSelection.
// Linked into test_magic_wand_plan.
#include "app/main.h"
#include "app/settings.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "editor/operations/selection_operations.h"
#include "game/creature.h"
#include "game/creatures.h"
#include "game/item.h"
#include "game/spawn.h"
#include "item_definitions/core/item_definition_fragments.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"
#include "map/tile_operations.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

namespace {

	constexpr int kFloor = 7;
	constexpr ServerItemId kGround = 500;

	// Sets one editor setting for the lifetime of the guard and restores it afterwards.
	class SettingGuard {
	public:
		SettingGuard(uint32_t key, int value) :
			key_(key), saved_(g_settings.getInteger(key)) {
			g_settings.setInteger(key, value);
		}
		~SettingGuard() {
			g_settings.setInteger(key_, saved_);
		}
		SettingGuard(const SettingGuard&) = delete;
		SettingGuard& operator=(const SettingGuard&) = delete;

	private:
		uint32_t key_;
		int saved_;
	};

	// Creature types live in the global database, and Catch2 reruns a test case body once per
	// SECTION: reuse a type registered by an earlier run instead of registering it again.
	CreatureType* TestCreatureType(const std::string& name, bool is_npc) {
		if (CreatureType* type = g_creatures[name]) {
			return type;
		}
		return g_creatures.addMissingCreatureType(name, is_npc);
	}

	// Defines the one ground item the tests use, for the lifetime of the guard.
	class GroundDefinition {
	public:
		GroundDefinition() {
			g_item_definitions.clear();
			ResolvedItemDefinitionRow row;
			row.server_id = kGround;
			row.client_id = kGround;
			row.group = ITEM_GROUP_GROUND;
			row.type = ITEM_TYPE_NONE;
			row.name = "arrival test ground";
			g_item_definitions.append(std::move(row));
		}
		~GroundDefinition() {
			g_item_definitions.clear();
		}
		GroundDefinition(const GroundDefinition&) = delete;
		GroundDefinition& operator=(const GroundDefinition&) = delete;
	};

	MapVersion VersionOf(MapVersionID otbm) {
		MapVersion version;
		version.otbm = otbm;
		return version;
	}

	// An empty editor map with one ground item defined, "Place spawn with creature", "Merge paste"
	// and "Merge move" off, and no automagic bordering (no brushes are loaded). OTBM 5 maps record
	// spawn kinds and save NPC radii.
	class ArrivalWorld {
	public:
		explicit ArrivalWorld(MapVersionID otbm = MAP_OTBM_1) :
			auto_spawn_(Config::AUTO_CREATE_SPAWN, 0),
			merge_paste_(Config::MERGE_PASTE, 0),
			merge_move_(Config::MERGE_MOVE, 0),
			automagic_(Config::USE_AUTOMAGIC, 0),
			version(VersionOf(otbm)),
			editor(copybuffer, version) {
		}

		Tile* Ground(int x, int y) {
			Tile* tile = editor.map.createTile(x, y, kFloor);
			tile->addItem(std::make_unique<Item>(kGround, 0));
			return tile;
		}

		Creature* Put(Tile* tile, CreatureType* type) {
			tile->creature = std::make_unique<Creature>(type);
			return tile->creature.get();
		}

		void AddSpawn(Tile* tile, int radius) {
			tile->spawn = std::make_unique<Spawn>(radius);
			editor.map.addSpawn(tile);
		}

		Tile* At(int x, int y) {
			return editor.map.getTile(x, y, kFloor);
		}

		void SelectGround(Tile* tile) {
			editor.selection.add(tile, tile->ground.get());
		}

		void PasteSelectionAt(int x, int y) {
			copybuffer.copy(editor, kFloor);
			copybuffer.paste(editor, Position(x, y, kFloor));
		}

	private:
		SettingGuard auto_spawn_;
		SettingGuard merge_paste_;
		SettingGuard merge_move_;
		SettingGuard automagic_;
		// Outlives the editor, whose tiles hold items of this definition.
		GroundDefinition ground_;

	public:
		CopyBuffer copybuffer;
		MapVersion version;
		Editor editor;
	};

	std::string NameAt(const Tile* tile) {
		return tile && tile->creature ? tile->creature->getName() : std::string();
	}

} // namespace

TEST_CASE("creature types for the arrival tests can be requested again", "[creature_placement]") {
	CreatureType* first = TestCreatureType("arrival test monster", false);
	REQUIRE(first);
	REQUIRE(TestCreatureType("arrival test monster", false) == first);
}

TEST_CASE("an arriving creature follows the placement rules on a tile", "[creature_placement]") {
	CreatureType* monster = TestCreatureType("arrival test monster", false);
	CreatureType* npc = TestCreatureType("arrival test npc", true);
	ArrivalWorld world;
	TileOperations::CreatureArrival arrival;

	SECTION("outside every spawn with auto spawn on: kept with a radius-1 spawn") {
		arrival.auto_create_spawn = true;
		Tile* tile = world.Ground(10, 10);
		world.Put(tile, monster);
		CHECK(TileOperations::placeArrivingCreature(tile, arrival, nullptr).result == CreaturePlacement::Result::Allowed);
		CHECK(tile->creature);
		REQUIRE(tile->spawn);
		CHECK(tile->spawn->getSize() == 1);
		CHECK(tile->spawn->getKinds() == 0); // the map does not record spawn kinds
		// Later arrivals of the same operation share the new spawn.
		CHECK(arrival.insideSpawn(Position(11, 11, kFloor), 0));
	}

	SECTION("a creature merged onto void has no tile to stand on") {
		Tile* tile = world.editor.map.createTile(40, 40, kFloor);
		world.Put(tile, monster);
		TileOperations::update(tile); // as merge() leaves it: no ground, no items
		CHECK(TileOperations::placeArrivingCreature(tile, arrival, nullptr).result == CreaturePlacement::Result::NoTile);
		CHECK_FALSE(tile->creature);
	}

	SECTION("a kept creature adds its kind to the tile's own spawn on maps that record kinds") {
		arrival.spawn_kinds = true;
		Tile* tile = world.Ground(10, 10);
		tile->spawn = std::make_unique<Spawn>(2);
		world.Put(tile, monster);
		REQUIRE(TileOperations::placeArrivingCreature(tile, arrival, nullptr).result == CreaturePlacement::Result::Allowed);
		CHECK(tile->spawn->getKinds() == Spawn::MONSTERS);
	}

	SECTION("a new spawn records the arriving creature's kind on maps that record kinds") {
		arrival.auto_create_spawn = true;
		arrival.spawn_kinds = true;
		Tile* monster_tile = world.Ground(10, 10);
		world.Put(monster_tile, monster);
		REQUIRE(TileOperations::placeArrivingCreature(monster_tile, arrival, nullptr).result == CreaturePlacement::Result::Allowed);
		REQUIRE(monster_tile->spawn);
		CHECK(monster_tile->spawn->getKinds() == Spawn::MONSTERS);

		Tile* npc_tile = world.Ground(20, 20);
		world.Put(npc_tile, npc);
		REQUIRE(TileOperations::placeArrivingCreature(npc_tile, arrival, nullptr).result == CreaturePlacement::Result::Allowed);
		REQUIRE(npc_tile->spawn);
		CHECK(npc_tile->spawn->getKinds() == Spawn::NPCS);
	}

	SECTION("outside every spawn with auto spawn off: left out") {
		Tile* tile = world.Ground(10, 10);
		world.Put(tile, monster);
		CHECK(TileOperations::placeArrivingCreature(tile, arrival, nullptr).result == CreaturePlacement::Result::NoSpawn);
		CHECK_FALSE(tile->creature);
		CHECK_FALSE(tile->spawn);
	}

	SECTION("a rejected arrival gives the tile its previous creature back") {
		Tile* tile = world.Ground(10, 10);
		world.Put(tile, monster);
		const TileOperations::ArrivalResult arrived = TileOperations::placeArrivingCreature(tile, arrival, std::make_unique<Creature>(npc));
		CHECK(arrived.result == CreaturePlacement::Result::NoSpawn);
		CHECK(NameAt(tile) == "arrival test npc");
		// The rejected creature is handed back, so a move can return it to where it came from.
		REQUIRE(arrived.rejected);
		CHECK(arrived.rejected->getName() == "arrival test monster");
	}

	SECTION("monsters are left out of protection zones, NPCs are kept") {
		arrival.auto_create_spawn = true;
		Tile* monster_tile = world.Ground(10, 10);
		world.Put(monster_tile, monster);
		monster_tile->setMapFlags(TILESTATE_PROTECTIONZONE);
		CHECK(TileOperations::placeArrivingCreature(monster_tile, arrival, nullptr).result == CreaturePlacement::Result::MonsterInProtectionZone);
		CHECK_FALSE(monster_tile->creature);

		Tile* npc_tile = world.Ground(20, 20);
		world.Put(npc_tile, npc);
		npc_tile->setMapFlags(TILESTATE_PROTECTIONZONE);
		CHECK(TileOperations::placeArrivingCreature(npc_tile, arrival, nullptr).result == CreaturePlacement::Result::Allowed);
		CHECK(npc_tile->creature);
	}
}

TEST_CASE("spawn coverage after a paste or move counts arriving and replaced spawns", "[creature_placement]") {
	ArrivalWorld world;
	TileOperations::CreatureArrival arrival;
	const Position here(10, 10, kFloor);

	SECTION("a spawn arriving in the same operation covers the tile") {
		arrival.arriving_spawns.push_back({ Position(12, 11, kFloor), 2 });
		CHECK(arrival.insideSpawn(here, 0));
		CHECK_FALSE(arrival.insideSpawn(Position(10, 10, kFloor - 1), 0)); // another floor
	}

	SECTION("a map spawn the operation replaces no longer covers the tile") {
		arrival.replaced_spawns.push_back({ Position(11, 10, kFloor), 3 });
		CHECK_FALSE(arrival.insideSpawn(here, 1));
		CHECK(arrival.insideSpawn(here, 2)); // another map spawn still reaches it
	}

	SECTION("a tile holding only a creature ignores what its location holds") {
		CreatureType* monster = TestCreatureType("arrival test monster", false);
		world.AddSpawn(world.Ground(31, 10), 2);
		Tile* bare = world.editor.map.createTile(30, 10, kFloor);
		world.Put(bare, monster);
		CHECK(bare->size() > 1); // Tile::size() counts the spawn reaching its location
		CHECK(TileOperations::holdsOnlyCreature(*bare));
		bare->setMapFlags(TILESTATE_PROTECTIONZONE);
		CHECK_FALSE(TileOperations::holdsOnlyCreature(*bare));
		CHECK_FALSE(TileOperations::holdsOnlyCreature(*world.Ground(32, 10)));
	}

	SECTION("noting incoming tiles: only spawns the operation removes count as replaced") {
		Tile* destination = world.Ground(30, 10);
		world.AddSpawn(destination, 3);
		Tile incoming(0, 0, kFloor);
		arrival.noteIncomingTile(incoming, Position(30, 10, kFloor), destination, false); // merged, no spawn of its own
		CHECK(arrival.replaced_spawns.empty());
		arrival.noteIncomingTile(incoming, Position(30, 10, kFloor), destination, true); // replaces the tile
		REQUIRE(arrival.replaced_spawns.size() == 1);
		CHECK(arrival.replaced_spawns.front().radius == 3);

		arrival.replaced_spawns.clear();
		incoming.spawn = std::make_unique<Spawn>(2);
		incoming.spawn->setNpcSize(5);
		arrival.noteIncomingTile(incoming, Position(30, 10, kFloor), destination, false); // merged with its own spawn
		CHECK(arrival.replaced_spawns.size() == 1);
		REQUIRE(arrival.arriving_spawns.size() == 1);
		CHECK(arrival.arriving_spawns.front().radius == 2); // the spawn's radius, not its NPC radius
	}
}

TEST_CASE("paste applies the placement rules to the map it leaves", "[creature_placement]") {
	CreatureType* monster = TestCreatureType("arrival test monster", false);
	CreatureType* npc = TestCreatureType("arrival test npc", true);
	ArrivalWorld world;

	SECTION("a rejected pasted creature leaves the destination's creature in place") {
		Tile* source = world.Ground(10, 10);
		world.editor.selection.add(source, world.Put(source, monster));
		Tile* destination = world.Ground(30, 10);
		world.AddSpawn(destination, 1);
		world.Put(destination, npc);
		destination->setMapFlags(TILESTATE_PROTECTIONZONE);

		world.PasteSelectionAt(30, 10); // creature only, so it is merged into the destination
		CHECK(NameAt(world.At(30, 10)) == "arrival test npc");
	}

	SECTION("a pasted spawn that lands off the map covers nothing") {
		Tile* creature_tile = world.Ground(10, 10);
		world.SelectGround(creature_tile);
		world.editor.selection.add(creature_tile, world.Put(creature_tile, monster));
		Tile* spawn_tile = world.Ground(12, 10);
		world.SelectGround(spawn_tile);
		world.AddSpawn(spawn_tile, 3);
		world.editor.selection.add(spawn_tile, spawn_tile->spawn.get());

		world.PasteSelectionAt(MAP_MAX_WIDTH - 1, 10); // the spawn tile lands at MAP_MAX_WIDTH + 1
		REQUIRE(world.At(MAP_MAX_WIDTH - 1, 10));
		CHECK_FALSE(world.At(MAP_MAX_WIDTH - 1, 10)->creature);
	}

	SECTION("a destination spawn the paste replaces no longer covers pasted creatures") {
		Tile* destination = world.Ground(30, 10);
		world.AddSpawn(destination, 3);
		Tile* plain = world.Ground(10, 10);
		world.SelectGround(plain);
		Tile* creature_tile = world.Ground(11, 10);
		world.SelectGround(creature_tile);
		world.editor.selection.add(creature_tile, world.Put(creature_tile, monster));

		world.PasteSelectionAt(30, 10); // the plain ground replaces the spawn's centre tile
		CHECK_FALSE(world.At(30, 10)->spawn);
		REQUIRE(world.At(31, 10));
		CHECK_FALSE(world.At(31, 10)->creature);
	}

	// The rule is checked on the tile as the paste leaves it, so no monster ends up on a PZ tile.
	SECTION("a replacing tile brings its own protection zone flag") {
		SettingGuard auto_spawn(Config::AUTO_CREATE_SPAWN, 1);
		world.Ground(30, 10)->setMapFlags(TILESTATE_PROTECTIONZONE);
		Tile* replacing = world.Ground(10, 10);
		world.SelectGround(replacing);
		world.editor.selection.add(replacing, world.Put(replacing, monster));

		world.PasteSelectionAt(30, 10);
		CHECK_FALSE(world.At(30, 10)->isPZ());
		CHECK(NameAt(world.At(30, 10)) == "arrival test monster");
	}

	SECTION("pasted creatures outside every spawn share the spawn made for the first one") {
		SettingGuard auto_spawn(Config::AUTO_CREATE_SPAWN, 1);
		for (const int x : { 10, 11 }) {
			Tile* source = world.Ground(x, 10);
			world.SelectGround(source);
			world.editor.selection.add(source, world.Put(source, monster));
		}

		world.PasteSelectionAt(30, 10);
		CHECK(NameAt(world.At(30, 10)) == "arrival test monster");
		CHECK(NameAt(world.At(31, 10)) == "arrival test monster");
		CHECK((world.At(30, 10)->spawn ? 1 : 0) + (world.At(31, 10)->spawn ? 1 : 0) == 1);
	}

	SECTION("a creature pasted onto void inside a spawn leaves no empty tile there") {
		world.AddSpawn(world.Ground(51, 10), 2);
		Tile* source = world.Ground(10, 10);
		world.editor.selection.add(source, world.Put(source, monster));

		world.PasteSelectionAt(50, 10); // creature only: nothing to stand on at (50, 10)
		CHECK_FALSE(world.At(50, 10));
	}

	SECTION("a creature pasted without ground next to pasted ground still needs ground") {
		SettingGuard auto_spawn(Config::AUTO_CREATE_SPAWN, 1);
		Tile* with_ground = world.Ground(10, 10);
		world.SelectGround(with_ground);
		world.editor.selection.add(with_ground, world.Put(with_ground, monster));
		Tile* creature_only = world.Ground(11, 10);
		world.editor.selection.add(creature_only, world.Put(creature_only, npc));

		world.PasteSelectionAt(30, 10); // the paste makes empty border tiles around (30, 10)
		CHECK(NameAt(world.At(30, 10)) == "arrival test monster");
		CHECK(NameAt(world.At(31, 10)).empty());
	}

	SECTION("a merged tile keeps the destination's protection zone") {
		Tile* destination = world.Ground(30, 10);
		world.AddSpawn(destination, 3);
		destination->setMapFlags(TILESTATE_PROTECTIONZONE);
		Tile* merging = world.Ground(10, 10);
		world.editor.selection.add(merging, world.Put(merging, monster));

		world.PasteSelectionAt(30, 10);
		CHECK(world.At(30, 10)->isPZ());
		CHECK_FALSE(world.At(30, 10)->creature);
	}
}

TEST_CASE("move applies the placement rules to the map it leaves", "[creature_placement]") {
	CreatureType* monster = TestCreatureType("arrival test monster", false);
	CreatureType* npc = TestCreatureType("arrival test npc", true);
	ArrivalWorld world;

	SECTION("a rejected moved creature leaves the destination's creature in place") {
		Tile* source = world.Ground(10, 10);
		world.AddSpawn(source, 1);
		world.editor.selection.add(source, world.Put(source, monster));
		Tile* destination = world.Ground(12, 10);
		world.AddSpawn(destination, 1);
		world.Put(destination, npc);
		destination->setMapFlags(TILESTATE_PROTECTIONZONE);

		SelectionOperations::moveSelection(world.editor, Position(-2, 0, 0));
		CHECK(NameAt(world.At(12, 10)) == "arrival test npc");
		CHECK_FALSE(world.At(12, 10)->isSelected()); // the selected arrival is gone from there
		CHECK(NameAt(world.At(10, 10)) == "arrival test monster"); // it stayed where it was
		CHECK_FALSE(world.At(10, 10)->isSelected()); // no longer part of the moved selection
	}

	SECTION("a rejected moved creature keeps its place even when its spawn moved") {
		Tile* source = world.Ground(10, 10);
		world.AddSpawn(source, 1);
		world.editor.selection.add(source, source->spawn.get()); // the spawn moves, the ground stays
		world.editor.selection.add(source, world.Put(source, monster));
		world.Ground(12, 10)->setMapFlags(TILESTATE_PROTECTIONZONE);

		SelectionOperations::moveSelection(world.editor, Position(-2, 0, 0));
		CHECK(world.At(12, 10)->spawn);
		CHECK_FALSE(world.At(12, 10)->creature); // a monster in a protection zone
		CHECK(NameAt(world.At(10, 10)) == "arrival test monster"); // it did not move, so it is not lost
	}

	SECTION("a creature moved onto void stays where it was and leaves no empty tile") {
		Tile* source = world.Ground(10, 10);
		world.AddSpawn(source, 1);
		world.editor.selection.add(source, world.Put(source, monster));

		SelectionOperations::moveSelection(world.editor, Position(-30, 0, 0));
		CHECK_FALSE(world.At(40, 10));
		CHECK(NameAt(world.At(10, 10)) == "arrival test monster");
	}

	SECTION("a destination spawn the move replaces no longer covers moved creatures") {
		Tile* destination = world.Ground(30, 10);
		world.AddSpawn(destination, 3);
		Tile* plain = world.Ground(10, 10);
		world.SelectGround(plain);
		Tile* creature_tile = world.Ground(11, 10);
		world.SelectGround(creature_tile);
		world.editor.selection.add(creature_tile, world.Put(creature_tile, monster));

		SelectionOperations::moveSelection(world.editor, Position(-20, 0, 0));
		CHECK_FALSE(world.At(30, 10)->spawn);
		CHECK_FALSE(world.At(31, 10)->creature);
		// Its ground moved too, so there is nothing left to stand on where it came from either.
		CHECK(NameAt(world.At(11, 10)).empty());
	}

	SECTION("a rejected moved creature is left out when a moved creature lands on its tile") {
		CreatureType* other = TestCreatureType("arrival test other monster", false);
		world.AddSpawn(world.Ground(10, 10), 3);
		world.editor.selection.add(world.At(10, 10), world.Put(world.At(10, 10), other));
		Tile* second = world.Ground(11, 10);
		world.editor.selection.add(second, world.Put(second, monster));
		world.Ground(12, 10)->setMapFlags(TILESTATE_PROTECTIONZONE);

		SelectionOperations::moveSelection(world.editor, Position(-1, 0, 0));
		CHECK(NameAt(world.At(11, 10)) == "arrival test other monster");
		CHECK_FALSE(world.At(10, 10)->creature);
		CHECK_FALSE(world.At(12, 10)->creature);
	}

	SECTION("a rejected moved creature is left out when a moved tile lands on its tile") {
		// A protection-zone ground moves one tile east, onto the monster's tile; the monster moves
		// onto another protection zone and is rejected. Its tile now holds the moved ground (its flag,
		// no spawn), which the monster was never checked against, so it does not come back there.
		Tile* moved_ground = world.Ground(10, 10);
		moved_ground->setMapFlags(TILESTATE_PROTECTIONZONE);
		world.SelectGround(moved_ground);
		Tile* source = world.Ground(11, 10);
		world.AddSpawn(source, 3);
		world.editor.selection.add(source, world.Put(source, monster));
		world.Ground(12, 10)->setMapFlags(TILESTATE_PROTECTIONZONE);

		SelectionOperations::moveSelection(world.editor, Position(-1, 0, 0));
		REQUIRE(world.At(11, 10));
		CHECK(world.At(11, 10)->ground); // the moved ground landed there
		CHECK_FALSE(world.At(11, 10)->creature);
		CHECK_FALSE(world.At(12, 10)->creature); // a monster in a protection zone
	}
}

// OTBM 5 spawns can have an NPC radius of their own; the placement rules, like the map's spawn count
// and the creature brush, use the spawn's radius for every kind of creature.
TEST_CASE("on maps with spawn kinds, arriving spawns reach creatures by the spawn's radius", "[creature_placement]") {
	CreatureType* monster = TestCreatureType("arrival test monster", false);
	CreatureType* npc = TestCreatureType("arrival test npc", true);
	ArrivalWorld world(MAP_OTBM_5);
	REQUIRE(world.editor.map.supportsZones());

	SECTION("a pasted spawn reaches pasted creatures by its radius, not its NPC radius") {
		Tile* spawn_tile = world.Ground(10, 10);
		world.SelectGround(spawn_tile);
		world.AddSpawn(spawn_tile, 1);
		spawn_tile->spawn->setNpcSize(4);
		world.editor.selection.add(spawn_tile, spawn_tile->spawn.get());
		Tile* monster_tile = world.Ground(13, 10);
		world.SelectGround(monster_tile);
		world.editor.selection.add(monster_tile, world.Put(monster_tile, monster));
		Tile* npc_tile = world.Ground(10, 13);
		world.SelectGround(npc_tile);
		world.editor.selection.add(npc_tile, world.Put(npc_tile, npc));

		world.PasteSelectionAt(100, 100);
		CHECK_FALSE(world.At(103, 100)->creature); // 3 tiles out: beyond the radius 1
		CHECK_FALSE(world.At(100, 103)->creature); // the NPC radius 4 does not count either
	}

	SECTION("a spawn made for a pasted creature records its kind") {
		SettingGuard auto_spawn(Config::AUTO_CREATE_SPAWN, 1);
		Tile* source = world.Ground(10, 10);
		world.SelectGround(source);
		world.editor.selection.add(source, world.Put(source, monster));

		world.PasteSelectionAt(30, 10);
		REQUIRE(world.At(30, 10)->spawn);
		CHECK(world.At(30, 10)->spawn->getKinds() == Spawn::MONSTERS);
	}

	SECTION("a moved spawn reaches moved creatures by its radius, not its NPC radius") {
		Tile* spawn_tile = world.Ground(10, 10);
		world.SelectGround(spawn_tile);
		world.AddSpawn(spawn_tile, 1);
		spawn_tile->spawn->setNpcSize(4);
		world.editor.selection.add(spawn_tile, spawn_tile->spawn.get());
		Tile* monster_tile = world.Ground(13, 10);
		world.SelectGround(monster_tile);
		world.editor.selection.add(monster_tile, world.Put(monster_tile, monster));
		Tile* npc_tile = world.Ground(10, 13);
		world.SelectGround(npc_tile);
		world.editor.selection.add(npc_tile, world.Put(npc_tile, npc));

		SelectionOperations::moveSelection(world.editor, Position(-90, -90, 0));
		CHECK_FALSE(world.At(103, 100)->creature);
		CHECK_FALSE(world.At(100, 103)->creature);
	}
}
