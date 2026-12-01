// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_CANVAS_SCROLL_H_
#define RME_UTIL_CANVAS_SCROLL_H_

#include <algorithm>

// Scroll decisions of NanoVGCanvas, free of wxWidgets so they can be unit-tested.
namespace rme::ui::scroll {

	/// Where a scrolled view stands: its offset, the height of its content and the
	/// client width its rows were laid out for (a width-only resize moves them too).
	struct State {
		int position = 0;
		int content_height = 0;
		int layout_width = 0;

		[[nodiscard]] constexpr bool operator==(const State&) const noexcept = default;
	};

	/// The offset kept inside 0..(content - client); 0 when the content fits.
	[[nodiscard]] constexpr int Clamp(int position, int content_height, int client_height) noexcept {
		return std::clamp(position, 0, std::max(0, content_height - client_height));
	}

	/// The offset after a wheel turn: one step per notch (120 units), clamped.
	[[nodiscard]] constexpr int AfterWheel(int position, int wheel_rotation, int step, int content_height, int client_height) noexcept {
		return Clamp(position - (wheel_rotation / 120) * step, content_height, client_height);
	}

	/// Whether the view must hit-test the pointer again: the content under a
	/// still pointer moved (new offset, content height or layout width), the pointer is
	/// over the view, and no such resync is already running.
	[[nodiscard]] constexpr bool HoverNeedsResync(State before, State after, bool pointer_over, bool resync_running) noexcept {
		return before != after && pointer_over && !resync_running;
	}

} // namespace rme::ui::scroll

#endif
