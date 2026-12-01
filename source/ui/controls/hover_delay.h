//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_CONTROLS_HOVER_DELAY_H_
#define RME_UI_CONTROLS_HOVER_DELAY_H_

#include <chrono>
#include <optional>

namespace rme::ui::tooltip {

	inline constexpr std::chrono::milliseconds kDefaultHoverDelay { 500 };

	// Pure hover-delay state machine: moving to another cell (or off the grid) restarts the wait;
	// each cell shows its tooltip once per hover.
	class HoverDelay {
	public:
		using Clock = std::chrono::steady_clock;

		// Returns true when the hovered cell changed, so any visible tooltip must be hidden.
		bool Hover(int index, Clock::time_point now) noexcept {
			const std::optional<int> next = (index >= 0) ? std::optional<int>(index) : std::nullopt;
			if (next == index_) {
				return false;
			}
			index_ = next;
			since_ = now;
			shown_ = false;
			return true;
		}

		void Reset() noexcept {
			index_.reset();
			shown_ = false;
		}

		[[nodiscard]] std::optional<int> Due(
			Clock::time_point now,
			std::chrono::milliseconds delay = kDefaultHoverDelay
		) const noexcept {
			if (!index_.has_value() || shown_ || now - since_ < delay) {
				return std::nullopt;
			}
			return index_;
		}

		void MarkShown() noexcept {
			shown_ = true;
		}

		// Time left until the hovered cell's tooltip is due; zero when nothing is waiting.
		// Handles OS timers firing a few milliseconds early without dropping the tip.
		[[nodiscard]] std::chrono::milliseconds Remaining(
			Clock::time_point now,
			std::chrono::milliseconds delay = kDefaultHoverDelay
		) const noexcept {
			if (!index_.has_value() || shown_) {
				return std::chrono::milliseconds::zero();
			}
			const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(now - since_);
			return waited >= delay ? std::chrono::milliseconds::zero() : delay - waited;
		}

		[[nodiscard]] std::optional<int> HoveredIndex() const noexcept {
			return index_;
		}

	private:
		std::optional<int> index_;
		bool shown_ = false;
		Clock::time_point since_ {};
	};

	struct PopupOrigin {
		int x = 0;
		int y = 0;
	};

	// Pure popup placement helper: places [w, h] `offset` px below-right of (px, py),
	// flipping left/up on display edges and falling back to reduced pointer gaps before allowing overlap.
	[[nodiscard]] constexpr PopupOrigin ComputePopupOrigin(
		int w,
		int h,
		int px,
		int py,
		int area_left,
		int area_top,
		int area_right,
		int area_bottom,
		int offset
	) noexcept {
		int pos_x = px + offset;
		int pos_y = py + offset;

		if (pos_x + w > area_right) {
			pos_x = px - offset - w;
		}
		if (pos_y + h > area_bottom) {
			pos_y = py - offset - h;
		}

		const int max_x = area_left > (area_right - w) ? area_left : (area_right - w);
		const int max_y = area_top > (area_bottom - h) ? area_top : (area_bottom - h);
		pos_x = pos_x < area_left ? area_left : (pos_x > max_x ? max_x : pos_x);
		pos_y = pos_y < area_top ? area_top : (pos_y > max_y ? max_y : pos_y);

		const bool overlaps = (px >= pos_x && px < pos_x + w && py >= pos_y && py < pos_y + h);
		if (!overlaps) {
			return { pos_x, pos_y };
		}

		// Try fixed offset first, then reduced gap down to 1 px along whichever edge still keeps cursor uncovered.
		if (px + offset + w <= area_right) {
			return { px + offset, pos_y };
		}
		if (px - offset - w >= area_left) {
			return { px - offset - w, pos_y };
		}
		if (py + offset + h <= area_bottom) {
			return { pos_x, py + offset };
		}
		if (py - offset - h >= area_top) {
			return { pos_x, py - offset - h };
		}

		int best_gap = 0;
		PopupOrigin best { pos_x, pos_y };
		const int right_gap = area_right - (px + w);
		if (right_gap >= 1) {
			const int gap = right_gap < offset ? right_gap : offset;
			if (gap > best_gap) {
				best_gap = gap;
				best = { px + gap, pos_y };
			}
		}
		const int left_gap = (px - w) - area_left;
		if (left_gap >= 1) {
			const int gap = left_gap < offset ? left_gap : offset;
			if (gap > best_gap) {
				best_gap = gap;
				best = { px - gap - w, pos_y };
			}
		}
		const int below_gap = area_bottom - (py + h);
		if (below_gap >= 1) {
			const int gap = below_gap < offset ? below_gap : offset;
			if (gap > best_gap) {
				best_gap = gap;
				best = { pos_x, py + gap };
			}
		}
		const int above_gap = (py - h) - area_top;
		if (above_gap >= 1) {
			const int gap = above_gap < offset ? above_gap : offset;
			if (gap > best_gap) {
				best_gap = gap;
				best = { pos_x, py - gap - h };
			}
		}
		return best;
	}

} // namespace rme::ui::tooltip

#endif
