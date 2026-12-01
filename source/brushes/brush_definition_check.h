//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_BRUSHES_BRUSH_DEFINITION_CHECK_H_
#define RME_BRUSHES_BRUSH_DEFINITION_CHECK_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

// Load-time checks of brush definitions that hold for every brush type (#1150: "validation
// belongs in warnings/validators, not name heuristics"). The loaders already report unknown item
// ids and items of the wrong group; this adds what only shows once every file is loaded.
namespace BrushDefinitionCheck {

	struct BrushFacts {
		std::string_view name;
		std::string_view type; // "ground", "wall", "doodad", ...
		std::size_t item_count = 0; // items the brush can place, borders included
	};

	// A brush that places nothing, e.g. a forward declaration (<brush name="ice" type="ground"/>)
	// that no file completes. One load-warnings line, or nothing.
	[[nodiscard]] std::optional<std::string> EmptyBrushWarning(const BrushFacts& facts);

} // namespace BrushDefinitionCheck

#endif
