//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_RENDERING_UI_RULER_GESTURE_H_
#define RME_RENDERING_UI_RULER_GESTURE_H_

#include "map/position.h"

#include <optional>

// State of the map ruler, one per canvas. Pure: no wx, map or drawing.
//
// Off -> (Enable) -> Armed -> (button down on A) -> Measuring(A, B follows the cursor)
//     -> (button up on B) -> Shown(A, B) -> (button down) -> Measuring again ...
// Disable (Ctrl+R again, Esc) returns to Off from any state and forgets the measurement.
// While the ruler is on it owns the action button, so nothing is drawn or selected.
class RulerGesture {
public:
	struct Measurement {
		Position from;
		Position to;
	};

	[[nodiscard]] bool IsEnabled() const noexcept {
		return enabled_;
	}
	[[nodiscard]] bool IsMeasuring() const noexcept {
		return measuring_;
	}
	// The current or last finished measurement; empty while armed or off.
	[[nodiscard]] std::optional<Measurement> Current() const noexcept {
		if (!enabled_ || !has_points_) {
			return std::nullopt;
		}
		return Measurement { from_, to_ };
	}

	void SetEnabled(bool enabled) noexcept {
		enabled_ = enabled;
		if (!enabled) {
			measuring_ = false;
			has_points_ = false;
		}
	}
	void Toggle() noexcept {
		SetEnabled(!enabled_);
	}

	// Returns true when the ruler consumed the press (it is on).
	bool OnButtonDown(const Position& at) noexcept {
		if (!enabled_) {
			return false;
		}
		from_ = at;
		to_ = at;
		has_points_ = true;
		measuring_ = true;
		return true;
	}

	// Returns true when the measured end moved, so the overlay needs a redraw.
	bool OnMotion(const Position& at) noexcept {
		if (!enabled_ || !measuring_ || at == to_) {
			return false;
		}
		to_ = at;
		return true;
	}

	// Returns true when the ruler consumed the release (it is on), even without a press before.
	bool OnButtonUp(const Position& at) noexcept {
		if (!enabled_) {
			return false;
		}
		if (measuring_) {
			to_ = at;
			measuring_ = false;
		}
		return true;
	}

	// Focus loss swallows the button release: keep the measurement as it is.
	void OnFocusLost() noexcept {
		measuring_ = false;
	}

	// Esc turns the ruler off. Returns true when it was on, so the key is consumed.
	bool OnEscape() noexcept {
		if (!enabled_) {
			return false;
		}
		SetEnabled(false);
		return true;
	}

private:
	bool enabled_ = false;
	bool measuring_ = false;
	bool has_points_ = false;
	Position from_;
	Position to_;
};

#endif
