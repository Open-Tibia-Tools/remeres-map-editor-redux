// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_SPRITE_FIT_H_
#define RME_UTIL_SPRITE_FIT_H_

#include <algorithm>

// How a composed sprite (32x32, or 64x32 for a 2x1 item, 32x64 for 1x2, ...)
// sits in a UI slot: scaled by the same factor on both axes, so it is never
// squashed, and centred, like OTClient and ObjectBuilder show items. Free of
// wxWidgets and NanoVG, so it can be unit-tested.
namespace rme::ui {

	struct SpriteBox {
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;

		[[nodiscard]] constexpr bool empty() const noexcept {
			return width <= 0.0f || height <= 0.0f;
		}
	};

	/// The largest box with the sprite's aspect ratio that fits the slot, centred in it.
	/// Empty when the sprite or the slot has no area.
	[[nodiscard]] constexpr SpriteBox FitSpriteInSlot(int sprite_width, int sprite_height, float slot_x, float slot_y, float slot_width, float slot_height) noexcept {
		if (sprite_width <= 0 || sprite_height <= 0 || slot_width <= 0.0f || slot_height <= 0.0f) {
			return {};
		}
		const float scale = std::min(slot_width / static_cast<float>(sprite_width), slot_height / static_cast<float>(sprite_height));
		const float width = static_cast<float>(sprite_width) * scale;
		const float height = static_cast<float>(sprite_height) * scale;
		return { slot_x + (slot_width - width) * 0.5f, slot_y + (slot_height - height) * 0.5f, width, height };
	}

	/// Where content of the given size starts so that it is centred in a square
	/// canvas of `canvas_size` (whole pixels; never negative).
	[[nodiscard]] constexpr int CenteredOffset(int content_size, int canvas_size) noexcept {
		return std::max(0, (canvas_size - content_size) / 2);
	}

} // namespace rme::ui

#endif
