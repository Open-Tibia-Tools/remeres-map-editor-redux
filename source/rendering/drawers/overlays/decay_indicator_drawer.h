//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_DECAY_INDICATOR_DRAWER_H_
#define RME_DECAY_INDICATOR_DRAWER_H_

#include <vector>
#include "map/position.h"

struct NVGcontext;
struct RenderView;

// Draws a "decay" pill in the bottom-right corner of every tile that holds a
// decaying item (Show > Show Decay Overlay). Positions are filled by
// MapOverlayCollector and cached by MapDrawer until the view or map changes.
class DecayIndicatorDrawer {
public:
	DecayIndicatorDrawer();
	~DecayIndicatorDrawer();

	void addDecay(const Position& pos);
	void clear();
	bool empty() const noexcept {
		return positions.empty();
	}
	void draw(NVGcontext* vg, const RenderView& view);

private:
	std::vector<Position> positions;
};

#endif
