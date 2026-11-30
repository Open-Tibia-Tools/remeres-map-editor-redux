#ifndef RME_RENDERING_CORE_ANIMATION_REPAINT_PACING_H_
#define RME_RENDERING_CORE_ANIMATION_REPAINT_PACING_H_

#include <algorithm>
#include <cstdint>

namespace rme::rendering {

	// Longest sleep of a paced animated view. The next change is re-evaluated at least this
	// often, so a stale estimate (for example after the animation clock was paused) heals itself.
	inline constexpr int kMaxAnimationRepaintDelayMs = 1000;

	// How long an animated view can wait before its next repaint: until the animation clock
	// reaches the earliest visible frame change. Both values are animation-clock milliseconds.
	// Never below 1 ms, so a change that is already due repaints on the next timer tick.
	[[nodiscard]] constexpr int AnimationRepaintDelayMs(int64_t next_change_at, int64_t now) noexcept {
		return static_cast<int>(std::clamp<int64_t>(next_change_at - now, 1, kMaxAnimationRepaintDelayMs));
	}

	// Whether the repaint timer should be (re)started for the change at next_change_at.
	// Idle fires after every batch of events (mouse moves included), and restarting a timer
	// counts its delay from scratch, so a running timer is only moved to an earlier change
	// (a pan or an edit since the last schedule can bring one on screen); otherwise a busy
	// event stream would keep pushing a due repaint back.
	[[nodiscard]] constexpr bool ShouldRestartAnimationRepaintTimer(bool timer_running, int64_t scheduled_change_at, int64_t next_change_at) noexcept {
		return !timer_running || next_change_at < scheduled_change_at;
	}

} // namespace rme::rendering

#endif
