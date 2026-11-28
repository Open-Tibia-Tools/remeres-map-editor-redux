//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_EDITOR_OPERATIONS_SELECTION_NARROW_H_
#define RME_EDITOR_OPERATIONS_SELECTION_NARROW_H_

#include "editor/operations/selection_narrow_plan.h"

class Editor;
class Item;
class Tile;

// "Keep only <group>": narrows the current selection to one entity group. It only deselects;
// the result is one ACTION_SELECT (one undo step) and the map is not marked as changed.
namespace SelectionNarrow {

	[[nodiscard]] ItemTraits CollectItemTraits(const Item& item, bool in_ground_slot);

	// What narrowing `tile` to `group` would do to its selected entities.
	struct TileEffect {
		bool keeps_any = false;
		bool drops_any = false;
	};
	[[nodiscard]] TileEffect InspectTile(const Tile& tile, EntityGroup group, bool border_is_ground);

	// Deselects every selected entity of `tile` outside `group`; never selects anything.
	void NarrowTile(Tile& tile, EntityGroup group, bool border_is_ground);

	// Narrows the editor's selection, with a cancellable progress bar on large selections.
	// Leaves the selection unchanged (no action) when nothing in it belongs to `group`.
	void Apply(Editor& editor, EntityGroup group);

} // namespace SelectionNarrow

#endif
