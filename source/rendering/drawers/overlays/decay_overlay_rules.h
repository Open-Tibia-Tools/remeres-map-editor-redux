// SPDX-License-Identifier: MIT
#ifndef RME_RENDERING_DRAWERS_OVERLAYS_DECAY_OVERLAY_RULES_H_
#define RME_RENDERING_DRAWERS_OVERLAYS_DECAY_OVERLAY_RULES_H_

// Pure rules of the Show > Show Decay Overlay map badges: when tiles are
// collected and where the "decay" pill sits on a tile. No wxWidgets, OpenGL
// or NanoVG here, so the rules are unit-tested on their own.
namespace rme::rendering::decay_overlay {

	// Same label LOD cutoff as tooltips, hooks and creature names.
	inline constexpr float kMaxLabelZoom = 10.0f;

	/// Whether the map collects decay badges: the toggle is on, the view is not
	/// the in-game preview mode, and labels are still readable at this zoom.
	[[nodiscard]] constexpr bool ShouldCollect(bool show_decay_overlay, bool ingame, float zoom) noexcept {
		return show_decay_overlay && !ingame && zoom <= kMaxLabelZoom;
	}

	struct BadgeRect {
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
	};

	// Gap between the decay pill and a creature spawn-time pill stacked below it.
	inline constexpr float kStackGap = 1.0f;

	/// The pill around a text of `text_width` x `text_height`, padded by
	/// `pad_x` / `pad_y` and kept `inset` pixels inside the bottom-right corner
	/// of the tile at (`tile_x`, `tile_y`) with side `tile_size` (screen pixels).
	/// `above_spawn_badge`: the tile also shows a creature spawn-time pill in that
	/// corner (same typography, so same height), so this pill sits right above it.
	[[nodiscard]] constexpr BadgeRect BadgeInBottomRightCorner(
		float tile_x, float tile_y, float tile_size, float text_width, float text_height, float pad_x, float pad_y, float inset,
		bool above_spawn_badge = false
	) noexcept {
		const float width = text_width + pad_x * 2.0f;
		const float height = text_height + pad_y * 2.0f;
		const float lift = above_spawn_badge ? height + kStackGap : 0.0f;
		return BadgeRect {
			.x = tile_x + tile_size - inset - width,
			.y = tile_y + tile_size - inset - height - lift,
			.width = width,
			.height = height,
		};
	}

	/// Whether a tile's creature shows a spawn-time pill (CreatureNameDrawer): a
	/// monster (not an NPC) with a spawn time.
	[[nodiscard]] constexpr bool HasSpawnTimeBadge(bool has_creature, bool is_npc, int spawn_time) noexcept {
		return has_creature && !is_npc && spawn_time > 0;
	}

} // namespace rme::rendering::decay_overlay

#endif
