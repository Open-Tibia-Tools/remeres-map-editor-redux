//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_GROUND_BORDER_CALCULATOR_H
#define RME_GROUND_BORDER_CALCULATOR_H

#include "app/main.h"

class BaseMap;
class Tile;
struct GroundBorderVariantSelection;

/**
 * @brief Handles the calculation of ground borders.
 */
class GroundBorderCalculator {
public:
	/**
	 * @brief Calculates and applies borders for a specific tile.
	 *
	 * @param map The map where the tile resides.
	 * @param tile The tile to calculate borders for.
	 * @param variant The border variant picked for one ground brush while painting with it.
	 *        Without one (and for every other brush) a brush with variants keeps the variant whose
	 *        border pieces surround the tile (ChooseBorderVariant), else its default set.
	 */
	static void calculate(BaseMap* map, Tile* tile, const GroundBorderVariantSelection* variant = nullptr);
};

#endif // RME_GROUND_BORDER_CALCULATOR_H
