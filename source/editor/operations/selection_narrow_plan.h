//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_EDITOR_OPERATIONS_SELECTION_NARROW_PLAN_H_
#define RME_EDITOR_OPERATIONS_SELECTION_NARROW_PLAN_H_

#include <array>
#include <cstdint>
#include <string_view>

// Pure decisions for "Keep only <group>": every selected entity belongs to exactly one group,
// and narrowing deselects the entities outside the chosen group. Nothing is ever selected.
namespace SelectionNarrow {

	enum class EntityGroup : uint8_t {
		Ground,
		Border,
		Wall,
		WallDecoration,
		Door,
		Carpet,
		Table,
		Doodad,
		Container,
		OtherItem,
		Creature,
		Spawn,
	};

	// Menu order; the menu ids follow it.
	inline constexpr std::array<EntityGroup, 12> kEntityGroups {
		EntityGroup::Ground,
		EntityGroup::Border,
		EntityGroup::Wall,
		EntityGroup::WallDecoration,
		EntityGroup::Door,
		EntityGroup::Carpet,
		EntityGroup::Table,
		EntityGroup::Doodad,
		EntityGroup::Container,
		EntityGroup::OtherItem,
		EntityGroup::Creature,
		EntityGroup::Spawn,
	};

	[[nodiscard]] constexpr std::string_view EntityGroupLabel(EntityGroup group) noexcept {
		switch (group) {
			case EntityGroup::Ground:
				return "Ground";
			case EntityGroup::Border:
				return "Borders";
			case EntityGroup::Wall:
				return "Walls";
			case EntityGroup::WallDecoration:
				return "Wall decorations";
			case EntityGroup::Door:
				return "Doors";
			case EntityGroup::Carpet:
				return "Carpets";
			case EntityGroup::Table:
				return "Tables";
			case EntityGroup::Doodad:
				return "Doodads";
			case EntityGroup::Container:
				return "Containers";
			case EntityGroup::OtherItem:
				return "Other items";
			case EntityGroup::Creature:
				return "Creatures";
			case EntityGroup::Spawn:
				return "Spawns";
		}
		return "";
	}

	// Plain facts about one item, gathered by CollectItemTraits.
	struct ItemTraits {
		bool in_ground_slot = false;
		bool has_ground_brush = false;
		// Drawn in the ground-border layer: brush borders and other "clip" items.
		bool border_layer = false;
		bool wall = false;
		bool wall_decoration_brush = false;
		bool hangable = false;
		// ITEM_TYPE_DOOR (OTB/XML) or a door of a wall brush (IsBrushDoor).
		bool door = false;
		bool carpet = false;
		bool table = false;
		bool doodad_brush = false;
		bool container = false;
	};

	// Exactly one group per item, by priority: door > wall decoration > wall > table > carpet >
	// border > ground slot > doodad > container > other. Tables and carpets come before the border
	// layer because client data marks many of them as clip items (AlwaysOnBottom, top order 1),
	// which Item::isBorderLayer() also reports. A doodad sitting in the ground slot (no ground
	// brush) stays a doodad.
	[[nodiscard]] constexpr EntityGroup ClassifyItem(const ItemTraits& traits) noexcept {
		if (traits.door) {
			return EntityGroup::Door;
		}
		if (traits.wall_decoration_brush || traits.hangable) {
			return EntityGroup::WallDecoration;
		}
		if (traits.wall) {
			return EntityGroup::Wall;
		}
		if (traits.table) {
			return EntityGroup::Table;
		}
		if (traits.carpet) {
			return EntityGroup::Carpet;
		}
		if (traits.border_layer) {
			return EntityGroup::Border;
		}
		if (traits.in_ground_slot) {
			return traits.doodad_brush && !traits.has_ground_brush ? EntityGroup::Doodad : EntityGroup::Ground;
		}
		if (traits.doodad_brush) {
			return EntityGroup::Doodad;
		}
		if (traits.container) {
			return EntityGroup::Container;
		}
		return EntityGroup::OtherItem;
	}

	// Whether an item of `item_group` stays selected when narrowing to `target`. With
	// BORDER_IS_GROUND on, the border-layer run directly above the ground counts as ground, the
	// same rule as selecting a ground (TileOperations::selectGround).
	[[nodiscard]] constexpr bool KeepsItem(EntityGroup target, EntityGroup item_group, bool in_ground_border_run, bool border_is_ground) noexcept {
		if (item_group == target) {
			return true;
		}
		return target == EntityGroup::Ground && border_is_ground && in_ground_border_run && item_group == EntityGroup::Border;
	}

} // namespace SelectionNarrow

#endif
