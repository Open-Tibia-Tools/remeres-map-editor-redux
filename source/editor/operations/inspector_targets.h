//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_TILE_PROPERTIES_INSPECTOR_TARGETS_H_
#define RME_UI_TILE_PROPERTIES_INSPECTOR_TARGETS_H_

#include "map/position.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>

class Editor;
class Item;
class Tile;

// One item the Tile Properties inspector edits: where it is, its stack row (ground first) and
// the id it had when the inspector listed it. Targets are resolved again on every edit, so an
// item that moved or changed since is skipped instead of edited by mistake. A target without
// a row names nothing.
struct InspectorItemTarget {
	Position position;
	std::optional<int> stack_row;
	uint32_t id = 0;
};

namespace InspectorTargets {

	// The item a target names on `tile`, or nullptr when the row is gone or holds another id.
	[[nodiscard]] Item* Resolve(Tile* tile, const InspectorItemTarget& target);

	// Copies every tile once, applies `mutate` to each resolved target item and adds one undoable
	// action with all changed tiles. Returns whether anything changed.
	bool Apply(Editor& editor, std::span<const InspectorItemTarget> targets, const std::function<bool(Item&)>& mutate);

	// Removes every resolved target item in one undoable action. Returns whether anything was removed.
	bool Delete(Editor& editor, std::span<const InspectorItemTarget> targets);

	// Makes exactly the resolved target items the editor selection (no history entry, like a
	// row pick in the panel).
	void Select(Editor& editor, std::span<const InspectorItemTarget> targets);

} // namespace InspectorTargets

#endif
