#ifndef RME_BRUSHES_CREATURE_CREATURE_PLACEMENT_H_
#define RME_BRUSHES_CREATURE_CREATURE_PLACEMENT_H_

// Decides whether a creature brush may place its creature on a tile, and why not.
// Pure rules, no map or wx dependency, so the decision is testable on its own.
namespace CreaturePlacement {

	enum class Result {
		Allowed,
		NoCreatureType,
		NoTile,
		TileBlocking,
		// Outside every spawn and "Place spawn with creature" is turned off.
		NoSpawn,
		// Monsters cannot be placed in protection zones; NPCs can.
		MonsterInProtectionZone,
	};

	struct Input {
		bool has_creature_type = false;
		bool has_tile = false;
		bool tile_blocking = false;
		// The tile already lies inside at least one spawn radius.
		bool inside_spawn = false;
		// "Place spawn with creature": a spawn is created on the tile when needed.
		bool auto_create_spawn = false;
		bool protection_zone = false;
		bool is_npc = false;
	};

	constexpr Result Check(const Input& input) {
		if (!input.has_creature_type) {
			return Result::NoCreatureType;
		}
		if (!input.has_tile) {
			return Result::NoTile;
		}
		if (input.tile_blocking) {
			return Result::TileBlocking;
		}
		if (!input.inside_spawn && !input.auto_create_spawn) {
			return Result::NoSpawn;
		}
		if (input.protection_zone && !input.is_npc) {
			return Result::MonsterInProtectionZone;
		}
		return Result::Allowed;
	}

	// Whether one tile of a creature brush drag (smear) is touched at all. Drawing skips tiles where the
	// creature cannot be placed; erasing skips tiles without a creature. A skipped tile gets no change,
	// so nothing is allocated on void and no empty undo entry is recorded.
	constexpr bool SmearTouchesTile(bool drawing, Result placement, bool tile_has_creature) {
		return drawing ? placement == Result::Allowed : tile_has_creature;
	}

	// What a paste or a move does with a creature it brings onto a tile: the brush's rules apply, so
	// an allowed creature outside every spawn gets its own spawn ("Place spawn with creature" is on),
	// and a rejected one is left out.
	enum class Arrival {
		Keep,
		KeepWithNewSpawn,
		Drop,
	};

	constexpr Arrival ForArrival(const Input& input) {
		if (Check(input) != Result::Allowed) {
			return Arrival::Drop;
		}
		return input.inside_spawn ? Arrival::Keep : Arrival::KeepWithNewSpawn;
	}

	// Whether a moved creature the rules reject stays on the tile it came from, as a creature that was
	// not selected would: only while that tile still has something to stand on (its ground may have
	// moved too), no other moved creature has landed there, and no moved tile landed there at all. A
	// landed tile brings its own ground, flags and spawn, which the creature was never checked against.
	constexpr bool StaysOnSource(bool source_has_footing, bool source_has_creature, bool moved_tile_landed) {
		return source_has_footing && !source_has_creature && !moved_tile_landed;
	}

	// Whether a spawn of `radius` reaches a tile at the offset (dx, dy, dz) from its centre.
	constexpr bool WithinSpawn(int dx, int dy, int dz, int radius) {
		return dz == 0 && dx >= -radius && dx <= radius && dy >= -radius && dy <= radius;
	}

	// Status bar text for a rejected placement; empty for Allowed.
	constexpr const char* Describe(Result result) {
		switch (result) {
			case Result::Allowed:
				return "";
			case Result::NoCreatureType:
				return "No creature selected.";
			case Result::NoTile:
				return "Creatures can only be placed on an existing tile.";
			case Result::TileBlocking:
				return "Creatures cannot be placed on a blocking tile.";
			case Result::NoSpawn:
				return "Outside every spawn. Place a spawn first or enable \"Place spawn with creature\".";
			case Result::MonsterInProtectionZone:
				return "Monsters cannot be placed in a protection zone.";
		}
		return "";
	}

} // namespace CreaturePlacement

#endif
