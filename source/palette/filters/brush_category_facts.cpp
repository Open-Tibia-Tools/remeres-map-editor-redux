//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"

#include "palette/filters/brush_category_facts.h"

#include "brushes/carpet/carpet_brush.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/door/door_brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/table/table_brush.h"
#include "brushes/wall/wall_brush.h"
#include "item_definitions/core/item_definition_store.h"

namespace PaletteFilters {

	namespace {

		// A ground brush with no <border> block and no optional border draws no border at all.
		bool HasNoBorder(const GroundBrush& ground) {
			return ground.getBorders().empty() && !ground.hasOptionalBorder();
		}

		bool IsBlocking(ServerItemId item_id) {
			const auto definition = g_item_definitions.get(item_id);
			return definition && definition.hasFlag(ItemFlag::Unpassable);
		}

	} // namespace

	std::optional<ItemFacts> FactsOfItem(ServerItemId item_id) {
		const auto definition = g_item_definitions.get(item_id);
		if (!definition) {
			return std::nullopt;
		}
		const ItemEditorData& editor = definition.editorData();
		const auto* ground = editor.brush ? editor.brush->as<GroundBrush>() : nullptr;
		return ItemFacts {
			.ground = definition.isGroundTile(),
			.border = definition.hasFlag(ItemFlag::IsBorder),
			.wall = definition.hasFlag(ItemFlag::IsWall),
			.table = definition.hasFlag(ItemFlag::IsTable),
			.carpet = definition.hasFlag(ItemFlag::IsCarpet),
			.door = definition.isDoor() || definition.hasFlag(ItemFlag::IsBrushDoor),
			.container = definition.isContainer(),
			.in_doodad_brush = editor.doodad_brush != nullptr,
			.in_brush = editor.brush != nullptr,
			.blocking = definition.hasFlag(ItemFlag::Unpassable),
			.brush_without_border = ground && HasNoBorder(*ground),
		};
	}

	std::optional<ItemFacts> FactsOfBrush(const Brush& brush) {
		if (const auto* raw = brush.as<RAWBrush>()) {
			return FactsOfItem(raw->getItemID());
		}
		if (const auto* ground = brush.as<GroundBrush>()) {
			return ItemFacts {
				.ground = true,
				.in_brush = true,
				.blocking = IsBlocking(ground->getPlacementItemId()),
				.brush_without_border = HasNoBorder(*ground),
			};
		}
		// Door brushes are checked before walls: both are wall-placed, but Doors is where doors go.
		if (brush.is<DoorBrush>()) {
			return ItemFacts { .door = true, .in_brush = true };
		}
		if (brush.is<WallBrush>()) {
			return ItemFacts { .wall = true, .in_brush = true };
		}
		if (brush.is<TableBrush>()) {
			return ItemFacts { .table = true, .in_brush = true };
		}
		if (brush.is<CarpetBrush>()) {
			return ItemFacts { .carpet = true, .in_brush = true };
		}
		if (brush.is<DoodadBrush>()) {
			return ItemFacts { .in_doodad_brush = true };
		}
		return std::nullopt;
	}

	bool BrushMatches(Category category, const Brush* brush) {
		if (category == Category::All) {
			return true;
		}
		if (!brush) {
			return false;
		}
		const std::optional<ItemFacts> facts = FactsOfBrush(*brush);
		return facts && Matches(category, *facts);
	}

} // namespace PaletteFilters
