#include "brushes/creature/creature_placement.h"
#include "brushes/creature/creature_left_out.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using CreaturePlacement::Check;
using CreaturePlacement::Describe;
using CreaturePlacement::Input;
using CreaturePlacement::Result;

namespace {

	// A plain walkable tile outside every spawn, with the default "Place spawn with creature" setting on.
	Input PlainTile() {
		Input input;
		input.has_creature_type = true;
		input.has_tile = true;
		input.auto_create_spawn = true;
		return input;
	}

} // namespace

TEST_CASE("plain tile with the default setting is allowed (a spawn will be created)", "[creature_placement]") {
	REQUIRE(Check(PlainTile()) == Result::Allowed);
}

TEST_CASE("inside an existing spawn placement does not depend on the setting", "[creature_placement]") {
	Input input = PlainTile();
	input.inside_spawn = true;
	input.auto_create_spawn = false;
	REQUIRE(Check(input) == Result::Allowed);
}

TEST_CASE("explicit opt-out outside every spawn is rejected with a reason", "[creature_placement]") {
	Input input = PlainTile();
	input.auto_create_spawn = false;
	REQUIRE(Check(input) == Result::NoSpawn);
	REQUIRE_FALSE(std::string_view(Describe(Result::NoSpawn)).empty());
}

TEST_CASE("monsters are rejected in protection zones, NPCs are not", "[creature_placement]") {
	Input monster = PlainTile();
	monster.protection_zone = true;
	REQUIRE(Check(monster) == Result::MonsterInProtectionZone);

	Input npc = monster;
	npc.is_npc = true;
	REQUIRE(Check(npc) == Result::Allowed);
}

TEST_CASE("missing creature type, missing tile and blocking tiles are rejected", "[creature_placement]") {
	Input no_type = PlainTile();
	no_type.has_creature_type = false;
	REQUIRE(Check(no_type) == Result::NoCreatureType);

	Input no_tile = PlainTile();
	no_tile.has_tile = false;
	REQUIRE(Check(no_tile) == Result::NoTile);

	Input blocking = PlainTile();
	blocking.tile_blocking = true;
	blocking.inside_spawn = true;
	REQUIRE(Check(blocking) == Result::TileBlocking);
}

TEST_CASE("every rejection has a status text and Allowed has none", "[creature_placement]") {
	REQUIRE(std::string_view(Describe(Result::Allowed)).empty());
	constexpr Result rejections[] = {
		Result::NoCreatureType,
		Result::NoTile,
		Result::TileBlocking,
		Result::NoSpawn,
		Result::MonsterInProtectionZone,
	};
	for (const Result result : rejections) {
		REQUIRE_FALSE(std::string_view(Describe(result)).empty());
	}
}

TEST_CASE("a creature smear touches only tiles it changes", "[creature_placement]") {
	// Drawing: only where the creature may be placed (#1172: no empty tiles, no no-op undo).
	REQUIRE(CreaturePlacement::SmearTouchesTile(true, Result::Allowed, false));
	REQUIRE(CreaturePlacement::SmearTouchesTile(true, Result::Allowed, true));
	for (const Result rejected : { Result::NoTile, Result::TileBlocking, Result::NoSpawn, Result::MonsterInProtectionZone }) {
		REQUIRE_FALSE(CreaturePlacement::SmearTouchesTile(true, rejected, false));
	}
	// Erasing: only tiles that hold a creature.
	REQUIRE(CreaturePlacement::SmearTouchesTile(false, Result::Allowed, true));
	REQUIRE_FALSE(CreaturePlacement::SmearTouchesTile(false, Result::Allowed, false));
}

TEST_CASE("a pasted or moved creature follows the brush's rules", "[creature_placement]") {
	using CreaturePlacement::Arrival;
	using CreaturePlacement::ForArrival;
	Input inside = PlainTile();
	inside.inside_spawn = true;
	REQUIRE(ForArrival(inside) == Arrival::Keep);
	// Outside every spawn: a spawn of its own when "Place spawn with creature" is on, else left out.
	Input outside = PlainTile();
	REQUIRE(ForArrival(outside) == Arrival::KeepWithNewSpawn);
	outside.auto_create_spawn = false;
	REQUIRE(ForArrival(outside) == Arrival::Drop);
	// Blocking tiles and monsters in a protection zone are left out even inside a spawn.
	Input blocking = inside;
	blocking.tile_blocking = true;
	REQUIRE(ForArrival(blocking) == Arrival::Drop);
	Input pz = inside;
	pz.protection_zone = true;
	REQUIRE(ForArrival(pz) == Arrival::Drop);
	pz.is_npc = true;
	REQUIRE(ForArrival(pz) == Arrival::Keep);
}

TEST_CASE("a spawn reaches tiles within its radius on its floor", "[creature_placement]") {
	using CreaturePlacement::WithinSpawn;
	REQUIRE(WithinSpawn(0, 0, 0, 0));
	REQUIRE(WithinSpawn(3, -3, 0, 3));
	REQUIRE_FALSE(WithinSpawn(4, 0, 0, 3));
	REQUIRE_FALSE(WithinSpawn(0, 0, 1, 3));
}

TEST_CASE("a rejected moved creature stays where it was while it can stand there", "[creature_placement]") {
	using CreaturePlacement::StaysOnSource;
	REQUIRE(StaysOnSource(true, false, false));
	REQUIRE_FALSE(StaysOnSource(false, false, false)); // its ground moved too
	REQUIRE_FALSE(StaysOnSource(true, true, true)); // another moved creature landed there
	REQUIRE_FALSE(StaysOnSource(true, false, true)); // a moved tile landed there: never checked against it
}

TEST_CASE("creatures left out are reported per reason", "[creature_placement]") {
	using CreaturePlacement::DescribeLeftOut;
	using CreaturePlacement::LeftOut;
	LeftOut none;
	none.add(Result::Allowed);
	REQUIRE(none.total() == 0);
	REQUIRE(DescribeLeftOut(none, "pasted creature", "left out").empty());

	LeftOut one_creature;
	one_creature.add(Result::NoTile);
	REQUIRE(DescribeLeftOut(one_creature, "moved creature", "stayed in place") == std::string("1 moved creature stayed in place: ") + Describe(Result::NoTile));

	LeftOut one_reason;
	one_reason.add(Result::NoSpawn);
	one_reason.add(Result::NoSpawn);
	REQUIRE(DescribeLeftOut(one_reason, "moved creature", "stayed in place") == std::string("2 moved creatures stayed in place: ") + Describe(Result::NoSpawn));

	LeftOut mixed;
	mixed.add(Result::TileBlocking);
	mixed.add(Result::MonsterInProtectionZone);
	mixed.add(Result::TileBlocking);
	REQUIRE(mixed.total() == 3);
	REQUIRE(mixed.counts().size() == 2);
	REQUIRE(
		DescribeLeftOut(mixed, "pasted creature", "left out") ==
		std::string("3 pasted creatures left out. 2: ") + Describe(Result::TileBlocking) + " 1: " + Describe(Result::MonsterInProtectionZone)
	);
}
