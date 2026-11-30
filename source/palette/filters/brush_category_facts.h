//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_FILTERS_BRUSH_CATEGORY_FACTS_H_
#define RME_PALETTE_FILTERS_BRUSH_CATEGORY_FACTS_H_

#include "item_definitions/core/item_definition_types.h"
#include "palette/filters/item_category_rules.h"

#include <optional>

class Brush;

// Reads the plain facts the category rules work on from item definitions and loaded brushes,
// so every palette (All Items and the brush palettes) filters the same way.
namespace PaletteFilters {

	// Facts of one item; empty when the id has no definition.
	[[nodiscard]] std::optional<ItemFacts> FactsOfItem(ServerItemId item_id);

	// Facts of a palette brush: a RAW brush takes its item's facts, item brushes (ground, wall,
	// door, table, carpet, doodad) their kind. Empty for brushes that place no item kind
	// (creatures, spawns, houses, eraser, ...): only "All" shows those.
	[[nodiscard]] std::optional<ItemFacts> FactsOfBrush(const Brush& brush);

	// Whether the category keeps this brush; "All" keeps every brush.
	[[nodiscard]] bool BrushMatches(Category category, const Brush* brush);

} // namespace PaletteFilters

#endif
