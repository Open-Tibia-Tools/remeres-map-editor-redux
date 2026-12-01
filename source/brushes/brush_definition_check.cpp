//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "brushes/brush_definition_check.h"

#include <format>

namespace BrushDefinitionCheck {

	std::optional<std::string> EmptyBrushWarning(const BrushFacts& facts) {
		if (facts.item_count != 0) {
			return std::nullopt;
		}
		return std::format("brush_definitions: brush=\"{}\" type={} places no items (declared but never defined?)", facts.name, facts.type);
	}

} // namespace BrushDefinitionCheck
