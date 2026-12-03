//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "rendering/drawers/entities/creature_name_drawer.h"
#include "rendering/drawers/entities/creature_label_layout.h"
#include "rendering/core/render_view.h"
#include "game/creature.h"
#include <nanovg.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace {

	NVGcolor toNvgColor(rme::rendering::LabelColor c) noexcept {
		return nvgRGBA(c.r, c.g, c.b, c.a);
	}

	[[nodiscard]] uint64_t hashNameFnv1a(std::string_view text) noexcept {
		uint64_t hash = 14695981039346656037ULL;
		for (const char ch : text) {
			hash ^= static_cast<uint8_t>(ch);
			hash *= 1099511628211ULL;
		}
		return hash;
	}

	[[nodiscard]] float computeNvgTextHeight(NVGcontext* vg, std::string_view text) {
		std::array<float, 4> bounds {};
		nvgTextBounds(vg, 0.0f, 0.0f, text.data(), text.data() + text.size(), bounds.data());
		return bounds[3] - bounds[1];
	}

	float measureCreatureTextHeight(NVGcontext* vg, std::string_view text) {
		if (!vg || text.empty()) {
			return 0.0f;
		}

		struct HeightSlot {
			uint64_t hash = 0;
			std::array<char, 64> key {};
			float height = 0.0f;
			uint8_t length = 0;
			bool occupied = false;
		};

		constexpr size_t kCacheCapacity = 1024;
		constexpr size_t kMaxProbeSteps = 8;
		static thread_local std::array<HeightSlot, kCacheCapacity> s_height_cache {};

		if (text.size() <= s_height_cache[0].key.size()) {
			const uint64_t hash = hashNameFnv1a(text);
			const size_t base_index = static_cast<size_t>(hash) & (kCacheCapacity - 1);
			for (size_t step = 0; step < kMaxProbeSteps; ++step) {
				HeightSlot& slot = s_height_cache[(base_index + step) & (kCacheCapacity - 1)];
				if (!slot.occupied) {
					const float height = computeNvgTextHeight(vg, text);
					slot.hash = hash;
					slot.length = static_cast<uint8_t>(text.size());
					std::copy_n(text.data(), slot.length, slot.key.data());
					slot.height = height;
					slot.occupied = true;
					return height;
				}
				if (slot.hash == hash && slot.length == text.size() &&
					std::string_view(slot.key.data(), slot.length) == text) {
					return slot.height;
				}
			}
		}

		return computeNvgTextHeight(vg, text);
	}

} // namespace

CreatureNameDrawer::CreatureNameDrawer() {
	labels.reserve(256);
}

CreatureNameDrawer::~CreatureNameDrawer() {
	clear();
}

void CreatureNameDrawer::clear() {
	labels.clear();
}

void CreatureNameDrawer::addLabel(const Position& pos, std::string_view name, const Creature* c, int displacement_x, int displacement_y) {
	const int spawntime = c ? c->getSpawnTime() : 0;
	const bool is_npc = c ? c->isNpc() : false;
	const bool has_timer = rme::rendering::ShouldDisplayCreatureTimer(is_npc, spawntime);
	if (name.empty() && !has_timer) {
		return;
	}
	labels.push_back(CreatureLabel {
		.pos = pos,
		.name = name,
		.spawntime = spawntime,
		.is_npc = is_npc,
		.displacement_x = displacement_x,
		.displacement_y = displacement_y
	});
}

void CreatureNameDrawer::draw(NVGcontext* vg, const RenderView& view, const CreatureLabelDrawOptions& options) {
	if (!vg || labels.empty() || (!options.show_names && !options.show_timers)) {
		return;
	}

	// When zoomed out far, skip text labels beyond 10% zoom (matching editor LOD policy)
	if (view.zoom > 10.0f) {
		return;
	}

	const float inv_zoom = 1.0f / view.zoom;

	nvgSave(vg);
	nvgFontSize(vg, rme::rendering::CreatureLabelConstants::kNameFontSize);
	nvgFontFace(vg, "creature");

	struct VisibleName {
		rme::rendering::CreatureNameBarLayout layout;
		std::string_view text;
	};
	struct VisibleTimer {
		rme::rendering::CreatureTimerLayout layout;
		std::array<char, 16> text_buf {};
		uint8_t text_len = 0;
	};
	static thread_local std::vector<VisibleName> visible_names;
	static thread_local std::vector<VisibleTimer> visible_timers;
	visible_names.clear();
	visible_timers.clear();

	const float screen_max_x = static_cast<float>(view.screensize_x) + 64.0f;
	const float screen_max_y = static_cast<float>(view.screensize_y) + 64.0f;

	for (const auto& label : labels) {
		if (label.pos.z != view.camera_pos.z) {
			continue;
		}

		int unscaled_x = 0;
		int unscaled_y = 0;
		if (!view.IsTileVisible(label.pos.x, label.pos.y, label.pos.z, unscaled_x, unscaled_y)) {
			continue;
		}

		const float screen_x = static_cast<float>(unscaled_x) * inv_zoom;
		const float screen_y = static_cast<float>(unscaled_y) * inv_zoom;

		// Strict frustum culling with safety margin
		if (screen_x < -64.0f || screen_x > screen_max_x || screen_y < -64.0f || screen_y > screen_max_y) {
			continue;
		}

		if (options.show_names && !label.name.empty()) {
			const float text_height = measureCreatureTextHeight(vg, label.name);
			visible_names.push_back(VisibleName {
				.layout = rme::rendering::ComputeCreatureNameBarLayout(
					screen_x,
					screen_y,
					inv_zoom,
					label.displacement_x,
					label.displacement_y,
					text_height
				),
				.text = label.name
			});
		}

		if (options.show_timers && rme::rendering::ShouldDisplayCreatureTimer(label.is_npc, label.spawntime)) {
			VisibleTimer timer;
			timer.layout = rme::rendering::ComputeCreatureTimerLayout(screen_x, screen_y, inv_zoom);
			const std::string_view formatted = rme::rendering::FormatSpawnTimerInto(timer.text_buf, label.spawntime);
			timer.text_len = static_cast<uint8_t>(formatted.size());
			if (timer.text_len > 0) {
				visible_timers.push_back(timer);
			}
		}
	}

	if (visible_names.empty() && visible_timers.empty()) {
		nvgRestore(vg);
		return;
	}

	const NVGcolor black = toNvgColor(rme::rendering::CreatureLabelPalette::kBlack);
	const NVGcolor green = toNvgColor(rme::rendering::CreatureLabelPalette::kGreen);

	if (!visible_names.empty()) {
		// Pass 1: Health bar black borders (31x4)
		nvgFillColor(vg, black);
		for (const auto& vn : visible_names) {
			nvgBeginPath(vg);
			nvgRect(vg, vn.layout.bar_background.x, vn.layout.bar_background.y, vn.layout.bar_background.w, vn.layout.bar_background.h);
			nvgFill(vg);
		}

		// Pass 2: Health bar green fills (29x2)
		nvgFillColor(vg, green);
		for (const auto& vn : visible_names) {
			nvgBeginPath(vg);
			nvgRect(vg, vn.layout.health_fill.x, vn.layout.health_fill.y, vn.layout.health_fill.w, vn.layout.health_fill.h);
			nvgFill(vg);
		}
	}

	// Pass 3: 8-way 1px black outline for names and timers
	nvgFillColor(vg, black);
	if (!visible_names.empty()) {
		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM);
		for (const auto& vn : visible_names) {
			const char* begin = vn.text.data();
			const char* end = vn.text.data() + vn.text.size();
			for (const auto& offset : rme::rendering::CreatureLabelConstants::kOutlineOffsets) {
				nvgText(vg, vn.layout.anchor_x + offset[0], vn.layout.name_bottom_y + offset[1], begin, end);
			}
		}
	}
	if (!visible_timers.empty()) {
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		for (const auto& vt : visible_timers) {
			const char* begin = vt.text_buf.data();
			const char* end = vt.text_buf.data() + vt.text_len;
			for (const auto& offset : rme::rendering::CreatureLabelConstants::kOutlineOffsets) {
				nvgText(vg, vt.layout.right_x + offset[0], vt.layout.bottom_y + offset[1], begin, end);
			}
		}
	}

	// Pass 4: Tibia #00BC00 foreground text for names and timers
	nvgFillColor(vg, green);
	if (!visible_names.empty()) {
		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM);
		for (const auto& vn : visible_names) {
			nvgText(vg, vn.layout.anchor_x, vn.layout.name_bottom_y, vn.text.data(), vn.text.data() + vn.text.size());
		}
	}
	if (!visible_timers.empty()) {
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM);
		for (const auto& vt : visible_timers) {
			nvgText(vg, vt.layout.right_x, vt.layout.bottom_y, vt.text_buf.data(), vt.text_buf.data() + vt.text_len);
		}
	}

	nvgRestore(vg);
}

void CreatureNameDrawer::DrawTibiaNameAndBar(
	NVGcontext* vg,
	float tile_screen_x,
	float tile_screen_y,
	float inv_zoom,
	std::string_view name,
	int displacement_x,
	int displacement_y,
	float elevation_offset
) {
	if (!vg || name.empty()) {
		return;
	}

	nvgSave(vg);
	nvgFontSize(vg, rme::rendering::CreatureLabelConstants::kNameFontSize);
	nvgFontFace(vg, "creature");
	nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BOTTOM);

	const float text_height = measureCreatureTextHeight(vg, name);
	const auto layout = rme::rendering::ComputeCreatureNameBarLayout(
		tile_screen_x,
		tile_screen_y,
		inv_zoom,
		displacement_x,
		displacement_y,
		text_height,
		elevation_offset
	);

	const NVGcolor black = toNvgColor(rme::rendering::CreatureLabelPalette::kBlack);
	const NVGcolor green = toNvgColor(rme::rendering::CreatureLabelPalette::kGreen);

	nvgBeginPath(vg);
	nvgRect(vg, layout.bar_background.x, layout.bar_background.y, layout.bar_background.w, layout.bar_background.h);
	nvgFillColor(vg, black);
	nvgFill(vg);

	nvgBeginPath(vg);
	nvgRect(vg, layout.health_fill.x, layout.health_fill.y, layout.health_fill.w, layout.health_fill.h);
	nvgFillColor(vg, green);
	nvgFill(vg);

	const char* begin = name.data();
	const char* end = name.data() + name.size();
	nvgFillColor(vg, black);
	for (const auto& offset : rme::rendering::CreatureLabelConstants::kOutlineOffsets) {
		nvgText(vg, layout.anchor_x + offset[0], layout.name_bottom_y + offset[1], begin, end);
	}

	nvgFillColor(vg, green);
	nvgText(vg, layout.anchor_x, layout.name_bottom_y, begin, end);
	nvgRestore(vg);
}
