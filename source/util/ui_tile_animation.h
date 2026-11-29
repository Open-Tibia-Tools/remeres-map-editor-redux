// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_UI_TILE_ANIMATION_H_
#define RME_UTIL_UI_TILE_ANIMATION_H_

#include <algorithm>
#include <cstdint>

class GameSprite;

// Animated items in UI views (palettes, item grids, lists, properties), apart
// from the map's own animation clock. Show > Animate UI Tiles turns it on or off.
namespace rme::ui::animation {

	// The soonest a view repaints for the next frame; keeps very short steps from spinning.
	inline constexpr int kMinRepaintDelayMs = 16;

	/// Milliseconds until the next frame boundary of an animation with this step.
	[[nodiscard]] constexpr int NextFrameDelayMs(int64_t elapsed_ms, int step_ms) noexcept {
		if (step_ms <= 0) {
			return 0;
		}
		const int64_t into_step = ((elapsed_ms % step_ms) + step_ms) % step_ms;
		return std::max(kMinRepaintDelayMs, static_cast<int>(step_ms - into_step));
	}

	/// A texture cache key for one frame. Frame 0 keeps the key, so still images
	/// share their entry with the frozen frame; other frames take bits 48 to 61,
	/// above sprite pointers and item keys and below the item key tag (bit 62).
	[[nodiscard]] constexpr uint64_t FrameCacheKey(uint64_t key, int frame) noexcept {
		if (frame <= 0) {
			return key;
		}
		return key ^ (static_cast<uint64_t>(frame & 0x3FFF) << 48);
	}

	/// Milliseconds since the first call, shared by every UI view so their animations stay in step.
	[[nodiscard]] int64_t ElapsedMs();

	/// Whether UI views animate (Config::SHOW_UI_TILE_ANIMATIONS).
	[[nodiscard]] bool Enabled();

	/// The frame to show now: 0 when animations are off or the sprite does not animate.
	[[nodiscard]] int CurrentFrame(const GameSprite& sprite);

	/// Milliseconds until this sprite shows its next frame; 0 when it will not change.
	[[nodiscard]] int RepaintDelayMs(const GameSprite& sprite);

} // namespace rme::ui::animation

#endif
