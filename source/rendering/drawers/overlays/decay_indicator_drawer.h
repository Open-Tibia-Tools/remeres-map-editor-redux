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

	// has_spawn_badge: the tile's creature has a spawn-time pill for the same corner.
	void addDecay(const Position& pos, bool has_spawn_badge);
	void clear();
	bool empty() const noexcept {
		return badges.empty();
	}
	// spawn_badges_visible: creature spawn-time pills are drawn (Show creatures), so
	// decay pills on those tiles stack above them.
	void draw(NVGcontext* vg, const RenderView& view, bool spawn_badges_visible);

private:
	struct DecayBadge {
		Position pos;
		bool has_spawn_badge = false;
	};
	std::vector<DecayBadge> badges;
};

#endif
