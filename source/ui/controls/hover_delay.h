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
			if (index == index_) {
				return false;
			}
			index_ = index;
			since_ = now;
			shown_ = false;
			return true;
		}

		void Reset() noexcept {
			index_ = -1;
			shown_ = false;
		}

		[[nodiscard]] std::optional<int> Due(
			Clock::time_point now,
			std::chrono::milliseconds delay = kDefaultHoverDelay
		) const noexcept {
			if (index_ < 0 || shown_ || now - since_ < delay) {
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
			if (index_ < 0 || shown_) {
				return std::chrono::milliseconds::zero();
			}
			const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(now - since_);
			return waited >= delay ? std::chrono::milliseconds::zero() : delay - waited;
		}

		[[nodiscard]] int HoveredIndex() const noexcept {
			return index_;
		}

	private:
		int index_ = -1;
		bool shown_ = false;
		Clock::time_point since_ {};
	};

} // namespace rme::ui::tooltip

#endif
