//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_GROUND_BORDER_CALCULATOR_H
#define RME_GROUND_BORDER_CALCULATOR_H

#include "app/main.h"

class BaseMap;
class Tile;
struct GroundBorderZOrderContext;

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
	 * @param z_order The z-order mode for the brush being painted (nullptr: the brush data decides).
	 */
	static void calculate(BaseMap* map, Tile* tile, const GroundBorderZOrderContext* z_order = nullptr);
};

#endif // RME_GROUND_BORDER_CALCULATOR_H
