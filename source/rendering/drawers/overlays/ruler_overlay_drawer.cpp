//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "rendering/drawers/overlays/ruler_overlay_drawer.h"

#include <nanovg.h>

#include <algorithm>

#include "ui/theme.h"

namespace {

	NVGcolor ThemeColor(Theme::Role role, unsigned char alpha) {
		const wxColour colour = Theme::Get(role);
		return nvgRGBA(colour.Red(), colour.Green(), colour.Blue(), alpha);
	}

	void OutlineTile(NVGcontext* vg, RulerScreenTile tile) {
		nvgRect(vg, tile.x, tile.y, tile.size, tile.size);
	}

} // namespace

void RulerOverlayDrawer::draw(
	NVGcontext* vg, RulerScreenTile from, RulerScreenTile to, std::string_view label, float view_width, float view_height,
	const RulerOverlayStyle& style
) const {
	if (!vg) {
		return;
	}

	const NVGcolor accent = ThemeColor(Theme::Role::Accent, 255);
	const NVGcolor halo = nvgRGBA(0, 0, 0, 160);

	nvgSave(vg);
	nvgLineJoin(vg, NVG_ROUND);
	nvgLineCap(vg, NVG_ROUND);

	// Both end tiles and the line between their centres, each over a dark halo so it reads on
	// light and dark ground alike.
	nvgBeginPath(vg);
	OutlineTile(vg, from);
	OutlineTile(vg, to);
	nvgMoveTo(vg, from.x + from.size * 0.5f, from.y + from.size * 0.5f);
	nvgLineTo(vg, to.x + to.size * 0.5f, to.y + to.size * 0.5f);
	nvgStrokeWidth(vg, style.line_width + 2.0f);
	nvgStrokeColor(vg, halo);
	nvgStroke(vg);
	nvgStrokeWidth(vg, style.line_width);
	nvgStrokeColor(vg, accent);
	nvgStroke(vg);

	if (!label.empty()) {
		nvgFontSize(vg, style.font_size);
		nvgFontFace(vg, "sans");
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);

		float bounds[4] = {};
		nvgTextBounds(vg, 0.0f, 0.0f, label.data(), label.data() + label.size(), bounds);
		const float box_width = (bounds[2] - bounds[0]) + style.padding * 2.0f;
		const float box_height = (bounds[3] - bounds[1]) + style.padding * 2.0f;

		// Below-right of the end tile, flipped or clamped so the box never leaves the view.
		float box_x = to.x + to.size + style.label_gap;
		float box_y = to.y + to.size + style.label_gap;
		if (box_x + box_width > view_width) {
			box_x = to.x - style.label_gap - box_width;
		}
		if (box_y + box_height > view_height) {
			box_y = to.y - style.label_gap - box_height;
		}
		box_x = std::clamp(box_x, 0.0f, std::max(0.0f, view_width - box_width));
		box_y = std::clamp(box_y, 0.0f, std::max(0.0f, view_height - box_height));

		nvgBeginPath(vg);
		nvgRoundedRect(vg, box_x, box_y, box_width, box_height, style.corner_radius);
		nvgFillColor(vg, ThemeColor(Theme::Role::TooltipBg, 235));
		nvgFill(vg);
		nvgStrokeWidth(vg, 1.0f);
		nvgStrokeColor(vg, accent);
		nvgStroke(vg);

		nvgFillColor(vg, ThemeColor(Theme::Role::TooltipBodyText, 255));
		nvgText(vg, box_x + style.padding - bounds[0], box_y + style.padding - bounds[1], label.data(), label.data() + label.size());
	}

	nvgRestore(vg);
}
