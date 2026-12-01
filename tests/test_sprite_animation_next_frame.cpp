#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "rendering/core/animation_repaint_pacing.h"
#include "rendering/core/sprite_animation.h"

using rme::rendering::AnimationDuration;
using rme::rendering::SpriteAnimation;
using rme::rendering::SpriteAnimationData;

namespace {

	SpriteAnimationData Uniform(uint16_t frames, int8_t loop_count, bool async, int16_t start_frame = 0) {
		SpriteAnimationData data;
		data.frame_count = frames;
		data.loop_count = loop_count;
		data.is_async = async;
		data.start_frame = start_frame;
		data.total_duration_ms = 500u * frames;
		return data;
	}

	SpriteAnimationData Timed(std::initializer_list<uint32_t> durations, int8_t loop_count, bool async, int16_t start_frame = 0) {
		SpriteAnimationData data;
		data.frame_count = static_cast<uint16_t>(durations.size());
		data.loop_count = loop_count;
		data.is_async = async;
		data.start_frame = start_frame;
		data.total_duration_ms = 0;
		for (const uint32_t ms : durations) {
			data.durations.push_back(AnimationDuration { ms, ms });
			data.total_duration_ms += ms;
		}
		return data;
	}

	struct Tile {
		int x, y, z;
	};

	constexpr std::array<Tile, 3> kTiles { { { 0, 0, 7 }, { 13, 5, 7 }, { 1000, 2000, 8 } } };

	// First moment after `elapsed` at which getFrame() returns another frame, searched up to `limit` ms.
	int64_t FirstChange(const SpriteAnimationData& data, int64_t elapsed, const Tile& tile, int64_t limit) {
		const int frame = SpriteAnimation::getFrame(data, elapsed, tile.x, tile.y, tile.z);
		for (int64_t k = 1; k <= limit; ++k) {
			if (SpriteAnimation::getFrame(data, elapsed + k, tile.x, tile.y, tile.z) != frame) {
				return k;
			}
		}
		return 0;
	}

	// Checks the reported delay against a millisecond scan of getFrame(). `exact` demands the delay to be
	// the first real change; otherwise it must only never be later than one.
	void CheckTimeline(const SpriteAnimationData& data, bool exact, std::initializer_list<int64_t> extra_starts = {}) {
		std::vector<int64_t> starts;
		for (int64_t e = 0; e <= 4000; e += 7) {
			starts.push_back(e);
		}
		starts.insert(starts.end(), extra_starts);
		for (const Tile& tile : kTiles) {
			for (const int64_t elapsed : starts) {
				const std::optional<uint32_t> delay = SpriteAnimation::getTimeToNextFrame(data, elapsed, tile.x, tile.y, tile.z);
				const int64_t first = FirstChange(data, elapsed, tile, 20000);
				INFO("elapsed " << elapsed << " tile " << tile.x << "," << tile.y << "," << tile.z << " delay "
								<< (delay ? std::to_string(*delay) : std::string("none")) << " first change " << first);
				// A reported delay is never zero: "no change" is std::nullopt.
				if (delay) {
					REQUIRE(*delay > 0);
				}
				if (first == 0) {
					// A frame that never changes again may still report a harmless boundary, but only a held one reports none.
					continue;
				}
				REQUIRE(delay.has_value());
				REQUIRE(*delay <= first);
				if (exact) {
					REQUIRE(*delay == first);
				}
			}
		}
	}

} // namespace

TEST_CASE("Next frame of a uniform forward loop is the next 500 ms tick", "[sprite_animation]") {
	CheckTimeline(Uniform(4, 0, false), true, { 123456789 });
	CheckTimeline(Uniform(3, 0, true), true, { 987654 });
	CheckTimeline(Uniform(5, 0, false, 2), true);
}

TEST_CASE("Next frame of a uniform ping-pong loop", "[sprite_animation]") {
	CheckTimeline(Uniform(4, -1, false), true);
	CheckTimeline(Uniform(3, -1, true), true);
}

TEST_CASE("Next frame of a timed forward loop follows the phase durations", "[sprite_animation]") {
	CheckTimeline(Timed({ 100, 250, 400 }, 0, false), true);
	CheckTimeline(Timed({ 100, 250, 400 }, 0, false, 2), true);
	CheckTimeline(Timed({ 120, 300, 80, 200 }, 0, true), true, { 7777777 });
	CheckTimeline(Timed({ 120, 300, 80, 200 }, 0, true, 255), true);
}

TEST_CASE("Next frame when the timeline length differs from the sum of its phases", "[sprite_animation]") {
	SpriteAnimationData shorter = Timed({ 100, 250, 400 }, 0, false);
	shorter.total_duration_ms = 500; // the last phase is cut by the cycle end
	CheckTimeline(shorter, false);
	SpriteAnimationData longer = Timed({ 100, 250, 400 }, 0, true);
	longer.total_duration_ms = 1000; // getFrame() holds the start phase after the listed phases
	CheckTimeline(longer, false);
}

TEST_CASE("Next frame of a timed ping-pong loop", "[sprite_animation]") {
	CheckTimeline(Timed({ 120, 300, 80, 200 }, -1, false), true);
	CheckTimeline(Timed({ 120, 300, 80, 200 }, -1, true), true, { 31337 });
}

TEST_CASE("Finite loops stop reporting changes once they hold their last frame", "[sprite_animation]") {
	const SpriteAnimationData timed = Timed({ 100, 200 }, 2, false);
	CheckTimeline(timed, false);
	CHECK_FALSE(SpriteAnimation::getTimeToNextFrame(timed, 600).has_value());
	CHECK_FALSE(SpriteAnimation::getTimeToNextFrame(timed, 5000).has_value());

	const SpriteAnimationData uniform = Uniform(3, 1, false);
	CheckTimeline(uniform, false);
	CHECK_FALSE(SpriteAnimation::getTimeToNextFrame(uniform, 1500).has_value());
	CHECK(SpriteAnimation::getTimeToNextFrame(uniform, 1499) == std::optional<uint32_t> { 1 });
}

TEST_CASE("Static and empty timelines never ask for a repaint", "[sprite_animation]") {
	CHECK_FALSE(SpriteAnimation::getTimeToNextFrame(Uniform(1, 0, false), 1234).has_value());
	SpriteAnimationData empty = Timed({ 100, 100 }, 0, false);
	empty.total_duration_ms = 0;
	CHECK_FALSE(SpriteAnimation::getTimeToNextFrame(empty, 50).has_value());
}

TEST_CASE("A negative clock waits until the timeline starts", "[sprite_animation]") {
	const SpriteAnimationData data = Uniform(4, 0, false);
	CHECK(SpriteAnimation::getTimeToNextFrame(data, -200) == std::optional<uint32_t> { 700 });
	CHECK(SpriteAnimation::getFrame(data, -200 + 699) == SpriteAnimation::getFrame(data, -200));
	CHECK(SpriteAnimation::getFrame(data, -200 + 700) != SpriteAnimation::getFrame(data, -200));
}

TEST_CASE("Paced repaint waits until the next visible frame change", "[animation_repaint_pacing]") {
	using rme::rendering::AnimationRepaintDelayMs;
	using rme::rendering::kMaxAnimationRepaintDelayMs;
	CHECK(AnimationRepaintDelayMs(10500, 10000) == 500);
	CHECK(AnimationRepaintDelayMs(10001, 10000) == 1);
	// A change that is already due (late timer, slow frame) repaints on the next tick.
	CHECK(AnimationRepaintDelayMs(10000, 10000) == 1);
	CHECK(AnimationRepaintDelayMs(9000, 10000) == 1);
	// Far-away changes are re-evaluated at least once a second.
	CHECK(AnimationRepaintDelayMs(60000, 10000) == kMaxAnimationRepaintDelayMs);
}

TEST_CASE("A running repaint timer only moves to an earlier frame change", "[animation_repaint_pacing]") {
	using rme::rendering::ShouldRestartAnimationRepaintTimer;
	// Nothing scheduled yet: start the timer.
	CHECK(ShouldRestartAnimationRepaintTimer(false, 0, 10500));
	// The timer fired (no longer running): schedule the next change, even a later one.
	CHECK(ShouldRestartAnimationRepaintTimer(false, 10500, 11000));
	// Idle after a mouse move with the same target must not push the due repaint back.
	CHECK_FALSE(ShouldRestartAnimationRepaintTimer(true, 10500, 10500));
	CHECK_FALSE(ShouldRestartAnimationRepaintTimer(true, 10500, 12000));
	// A pan or edit brought an earlier change on screen: move the timer forward.
	CHECK(ShouldRestartAnimationRepaintTimer(true, 10500, 10200));
}

TEST_CASE("Idle repaint decision: paced only while nothing needs the continuous loop", "[animation_repaint_pacing]") {
	using rme::rendering::AnimationRepaint;
	using rme::rendering::AnimationRepaintInputs;
	using rme::rendering::DecideAnimationRepaint;

	const AnimationRepaintInputs animated { .has_visible_animation = true };

	SECTION("Balanced and Power saver pace a visible animation") {
		CHECK(DecideAnimationRepaint(animated) == AnimationRepaint::Paced);
	}
	SECTION("A static view does not repaint by itself") {
		CHECK(DecideAnimationRepaint({}) == AnimationRepaint::None);
		CHECK(DecideAnimationRepaint({ .pace_animation_repaints = false }) == AnimationRepaint::None);
	}
	SECTION("Standard mode keeps the classic continuous loop") {
		CHECK(DecideAnimationRepaint({ .pace_animation_repaints = false, .has_visible_animation = true }) == AnimationRepaint::Continuous);
		CHECK(DecideAnimationRepaint({ .pace_animation_repaints = false, .has_incomplete_chunks = true }) == AnimationRepaint::Continuous);
	}
	SECTION("Chunks waiting for sprites repaint continuously, animated or not") {
		CHECK(DecideAnimationRepaint({ .has_visible_animation = true, .has_incomplete_chunks = true }) == AnimationRepaint::Continuous);
		CHECK(DecideAnimationRepaint({ .has_incomplete_chunks = true }) == AnimationRepaint::Continuous);
	}
	SECTION("A selection drag repaints continuously while something animates") {
		AnimationRepaintInputs in = animated;
		in.selection_dragging = true;
		CHECK(DecideAnimationRepaint(in) == AnimationRepaint::Continuous);
		in.has_visible_animation = false;
		CHECK(DecideAnimationRepaint(in) == AnimationRepaint::None);
	}
	SECTION("A brush or paste preview counts only while the cursor is over the canvas") {
		AnimationRepaintInputs in = animated;
		in.hover_preview_active = true;
		in.cursor_inside_canvas = true;
		CHECK(DecideAnimationRepaint(in) == AnimationRepaint::Continuous);
		in.cursor_inside_canvas = false;
		CHECK(DecideAnimationRepaint(in) == AnimationRepaint::Paced);
		in.hover_preview_active = false;
		in.cursor_inside_canvas = true; // cursor over the canvas without a preview
		CHECK(DecideAnimationRepaint(in) == AnimationRepaint::Paced);
	}
}
