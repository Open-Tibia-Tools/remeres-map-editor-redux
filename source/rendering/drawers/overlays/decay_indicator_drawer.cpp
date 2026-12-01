//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "rendering/drawers/overlays/decay_indicator_drawer.h"
#include "rendering/drawers/overlays/decay_overlay_rules.h"
#include "rendering/core/render_view.h"
#include <nanovg.h>
#include <string_view>

namespace {
	constexpr std::string_view kDecayLabel = "decay";
	// Same pill typography as the creature spawn-time badge (CreatureNameDrawer).
	constexpr float kFontSize = 11.0f;
	constexpr float kPaddingX = 4.0f;
	constexpr float kPaddingY = 2.0f;
	constexpr float kCornerInset = 1.0f;
	constexpr float kCornerRadius = 3.0f;
}

DecayIndicatorDrawer::DecayIndicatorDrawer() {
	badges.reserve(256);
}

DecayIndicatorDrawer::~DecayIndicatorDrawer() = default;

void DecayIndicatorDrawer::addDecay(const Position& pos, bool has_spawn_badge) {
	badges.push_back(DecayBadge { .pos = pos, .has_spawn_badge = has_spawn_badge });
}

void DecayIndicatorDrawer::clear() {
	badges.clear();
}

void DecayIndicatorDrawer::draw(NVGcontext* vg, const RenderView& view, bool spawn_badges_visible) {
	if (badges.empty() || !vg || view.zoom > rme::rendering::decay_overlay::kMaxLabelZoom) {
		return;
	}

	nvgSave(vg);
	nvgFontSize(vg, kFontSize);
	nvgFontFace(vg, "sans");
	nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);

	// The label never changes, so it is measured once per frame.
	float bounds[4];
	nvgTextBounds(vg, 0.0f, 0.0f, kDecayLabel.data(), kDecayLabel.data() + kDecayLabel.size(), bounds);
	const float text_width = bounds[2] - bounds[0];
	const float text_height = bounds[3] - bounds[1];

	const float zoom_factor = 1.0f / view.zoom;
	const float tile_size = 32.0f * zoom_factor;

	// Pass 1: backgrounds, pass 2: text, so NanoVG keeps one fill state per pass.
	for (const int pass : { 0, 1 }) {
		nvgFillColor(vg, pass == 0 ? nvgRGBA(0, 0, 0, 160) : nvgRGBA(255, 255, 255, 255));
		for (const DecayBadge& entry : badges) {
			const Position& pos = entry.pos;
			if (pos.z != view.floor) {
				continue;
			}
			int unscaled_x = 0;
			int unscaled_y = 0;
			if (!view.IsTileVisible(pos.x, pos.y, pos.z, unscaled_x, unscaled_y)) {
				continue;
			}

			const auto badge = rme::rendering::decay_overlay::BadgeInBottomRightCorner(
				static_cast<float>(unscaled_x) * zoom_factor, static_cast<float>(unscaled_y) * zoom_factor, tile_size, text_width,
				text_height, kPaddingX, kPaddingY, kCornerInset, spawn_badges_visible && entry.has_spawn_badge
			);
			if (pass == 0) {
				nvgBeginPath(vg);
				nvgRoundedRect(vg, badge.x, badge.y, badge.width, badge.height, kCornerRadius);
				nvgFill(vg);
			} else {
				nvgText(vg, badge.x + kPaddingX - bounds[0], badge.y + kPaddingY - bounds[1], kDecayLabel.data(), kDecayLabel.data() + kDecayLabel.size());
			}
		}
	}

	nvgRestore(vg);
}
