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

	// How an idle, animated map view keeps its picture current.
	enum class AnimationRepaint {
		None, // nothing on screen changes by itself
		Paced, // repaint at the next visible frame change (one-shot timer)
		Continuous, // repaint on every idle (the classic loop)
	};

	struct AnimationRepaintInputs {
		bool pace_animation_repaints = true; // from the performance mode
		bool has_visible_animation = false; // the last frame drew something that animates
		bool has_incomplete_chunks = false; // visible chunks still wait for sprites
		bool selection_dragging = false;
		bool hover_preview_active = false; // a brush or paste preview follows the cursor
		bool cursor_inside_canvas = false; // only read with hover_preview_active; callers may skip the query otherwise
	};

	// Chunks still waiting for sprites keep the continuous loop so their retry re-bakes promptly.
	// So do the interactive previews (selection drag, brush or paste preview under the cursor):
	// they draw sprites outside the chunks, whose frame changes the pacer does not track.
	[[nodiscard]] constexpr AnimationRepaint DecideAnimationRepaint(const AnimationRepaintInputs& in) noexcept {
		const bool previewing = in.selection_dragging || (in.hover_preview_active && in.cursor_inside_canvas);
		const bool paced = in.pace_animation_repaints && !in.has_incomplete_chunks && !previewing;
		if (paced) {
			return in.has_visible_animation ? AnimationRepaint::Paced : AnimationRepaint::None;
		}
		return (in.has_visible_animation || in.has_incomplete_chunks) ? AnimationRepaint::Continuous : AnimationRepaint::None;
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
