//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_RULER_OVERLAY_DRAWER_H_
#define RME_RULER_OVERLAY_DRAWER_H_

#include <string_view>

struct NVGcontext;

// A tile on screen: top-left corner and side length, in NanoVG units.
struct RulerScreenTile {
	float x = 0.0f;
	float y = 0.0f;
	float size = 0.0f;
};

// Sizes in canvas pixels; the caller converts from DIPs (FromDIP) so the overlay follows DPI, not
// map zoom. Tile positions come in the same units.
struct RulerOverlayStyle {
	float line_width = 2.0f;
	float font_size = 13.0f;
	float padding = 4.0f;
	float corner_radius = 3.0f;
	float label_gap = 6.0f;
};

// Draws the map ruler in screen space with NanoVG: both end tiles outlined, a line between their
// centres and a label box next to the end tile, kept inside the view. Theme colors, no allocations.
class RulerOverlayDrawer {
public:
	void draw(
		NVGcontext* vg, RulerScreenTile from, RulerScreenTile to, std::string_view label, float view_width, float view_height,
		const RulerOverlayStyle& style
	) const;
};

#endif
