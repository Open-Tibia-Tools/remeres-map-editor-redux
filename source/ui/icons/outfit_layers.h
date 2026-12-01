// SPDX-License-Identifier: MIT
#ifndef RME_UI_ICONS_OUTFIT_LAYERS_H_
#define RME_UI_ICONS_OUTFIT_LAYERS_H_

#include "ui/icons/sprite_icon_bounds.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>

// The decisions of the outfit composition (rme::ui::ComposeOutfit): which addon
// patterns, layers and frames are drawn, where each sprite part lands and how
// big the frame is. Free of GameSprite and the graphics, so they can be unit-tested.
namespace rme::ui::outfit {

	/// Whether pattern_y (0 = the base outfit, 1.. = addon 1..) is worn with this
	/// lookAddon bitmask. The base outfit is always worn.
	[[nodiscard]] constexpr bool WearsAddon(int look_addon, int pattern_y) noexcept {
		if (pattern_y == 0) {
			return true;
		}
		if (pattern_y < 0 || pattern_y > 31) {
			return false;
		}
		return (look_addon & (1 << (pattern_y - 1))) != 0;
	}

	/// The frame to draw: `frame` when the sprite has it, otherwise the still pose (0).
	[[nodiscard]] constexpr int ClampFrame(int frame_count, int frame) noexcept {
		return (frame > 0 && frame < frame_count) ? frame : 0;
	}

	/// Whether a layer is coloured through the outfit template: two layers are a
	/// body and its colour mask, four are two bodies and their masks; a mount with
	/// more than one layer is coloured too.
	[[nodiscard]] constexpr bool UsesColourTemplate(int layer_count, bool is_mount) noexcept {
		return layer_count == 2 || layer_count == 4 || (is_mount && layer_count > 1);
	}

	/// Whether a layer is drawn: colour masks are not. A mount draws only its
	/// coloured first layer, as the map does.
	[[nodiscard]] constexpr bool IsDrawnLayer(int layer_count, int layer, bool is_mount) noexcept {
		if (is_mount && layer_count > 1) {
			return layer == 0;
		}
		if (layer_count == 2) {
			return layer == 0;
		}
		if (layer_count == 4) {
			return layer == 0 || layer == 2;
		}
		return true;
	}

	/// Where part `part` of a sprite starts along one axis: parts stack from the
	/// far end, so the offset is the size of every part after it.
	[[nodiscard]] constexpr int PartOffset(std::span<const int> part_sizes, int part) noexcept {
		int offset = 0;
		for (int next = part + 1; next < static_cast<int>(part_sizes.size()); ++next) {
			offset += part_sizes[static_cast<size_t>(next)];
		}
		return offset;
	}

	/// The box every drawn pattern fits in. The body starts at (0, 0); a mount
	/// is shifted by its draw offset, so the box may start at negative coordinates.
	struct Bounds {
		int min_x = 0;
		int min_y = 0;
		int max_x = 0;
		int max_y = 0;

		constexpr void Include(int width, int height, int offset_x, int offset_y) noexcept {
			min_x = std::min(min_x, offset_x);
			min_y = std::min(min_y, offset_y);
			max_x = std::max(max_x, offset_x + width);
			max_y = std::max(max_y, offset_y + height);
		}

		[[nodiscard]] constexpr int Width() const noexcept {
			return max_x - min_x;
		}
		[[nodiscard]] constexpr int Height() const noexcept {
			return max_y - min_y;
		}
	};

	/// Validates composed outfit dimensions against `max_dimension` and RGBA byte
	/// count overflow, returning `width * height * 4` or `std::nullopt`.
	[[nodiscard]] constexpr std::optional<size_t> ValidOutfitRgbaBytes(
		int width, int height, int max_dimension = kMaxSpriteIconDimension
	) noexcept {
		if (width <= 0 || height <= 0 || max_dimension <= 0 || width > max_dimension || height > max_dimension) {
			return std::nullopt;
		}
		const auto w = static_cast<size_t>(width);
		const auto h = static_cast<size_t>(height);
		if (w > (std::numeric_limits<size_t>::max() / 4) / h) {
			return std::nullopt;
		}
		return w * h * 4;
	}

} // namespace rme::ui::outfit

#endif
