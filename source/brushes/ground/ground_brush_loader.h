//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_GROUND_BRUSH_LOADER_H
#define RME_GROUND_BRUSH_LOADER_H

#include "app/main.h"
#include "brushes/ground/ground_brush.h"

#include <string>
#include <vector>

namespace pugi {
	class xml_node;
}

/**
 * @brief Handles loading of GroundBrush configuration from XML.
 */
class GroundBrushLoader {
public:
	/**
	 * @brief Loads the ground brush configuration.
	 *
	 * @param brush The GroundBrush instance to populate.
	 * @param node The XML node containing configuration.
	 * @param warnings List to append any warnings to.
	 * @return true if loading was successful, false otherwise.
	 */
	static bool load(GroundBrush& brush, pugi::xml_node node, std::vector<std::string>& warnings);

private:
	// Skipped: the block was left out with a warning; Failed: the brush does not load.
	enum class BorderLoad { Added, Skipped, Failed };

	// One <border> block (with its <specific> cases) into `target`: the default set or a variant's.
	static BorderLoad loadBorderBlock(
		GroundBrush& brush, pugi::xml_node node, GroundBrush::BorderBlocks& target, std::vector<std::string>& warnings
	);
	// One <alternate_border>: its <border> children become a named variant set (false: load failed).
	static bool loadBorderVariant(GroundBrush& brush, pugi::xml_node node, std::vector<std::string>& warnings);
};

#endif // RME_GROUND_BRUSH_LOADER_H
