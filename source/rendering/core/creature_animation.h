// SPDX-License-Identifier: MIT
#ifndef RME_RENDERING_CORE_CREATURE_ANIMATION_H_
#define RME_RENDERING_CORE_CREATURE_ANIMATION_H_

#include <algorithm>
#include <cstdint>
#include <optional>

// Creature animation rules shared by the map viewport (ChunkCacheManager,
// CreatureDrawer), the In-Game Preview and UI views (palettes, lists). Pure
// C++: no wxWidgets, OpenGL or GameSprite here, so every rule is unit-tested.
// Follows OTClient: Idle frame groups, walking_group fallback for one-frame
// Idle outfits (10.57+), AnimateAlways and classic walk cycles that skip the
// standing frame 0 (pre-10.50).
namespace rme::rendering::animation {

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

	// OTClient creature step ceilings (creature.cpp): <=2 walk phases pause up to
	// 205 ms between steps; >2 walk phases (e.g. 8-frame FrameGroupMoving) cap at 80 ms.
	inline constexpr int kCreatureWalkStepSlowMs = 205;
	inline constexpr int kCreatureWalkStepMultiMs = 80;

	struct CreatureAnimationSpec {
		int frames = 1;
		bool using_walking_group = false;
		bool animate_always = false;
		bool has_explicit_durations = false;
		int idle_frame = 0;
		int idle_step_ms = 0;
	};

	/// Default OTClient walk step duration in ms for a walking phase count.
	[[nodiscard]] constexpr int CreatureWalkStepMs(int walk_phases) noexcept {
		if (walk_phases <= 1) {
			return 0;
		}
		return walk_phases > 2 ? kCreatureWalkStepMultiMs : kCreatureWalkStepSlowMs;
	}

	/// Millisecond step duration of a creature animation; 0 when static.
	[[nodiscard]] constexpr int CreatureAnimationStepMs(const CreatureAnimationSpec& spec) noexcept {
		if (spec.frames <= 1) {
			return 0;
		}
		if (spec.using_walking_group) {
			return CreatureWalkStepMs(spec.frames);
		}
		if (spec.has_explicit_durations) {
			return std::max(0, spec.idle_step_ms);
		}
		if (spec.animate_always) {
			return std::max(1, (1000 + spec.frames / 2) / spec.frames);
		}
		const int walk_phases = spec.frames > 2 ? spec.frames - 1 : 2;
		return CreatureWalkStepMs(walk_phases);
	}

	/// The animation frame of a creature, following OTClient walking/idle/animateAlways rules.
	[[nodiscard]] constexpr int CreatureAnimationFrame(const CreatureAnimationSpec& spec, int64_t elapsed_ms) noexcept {
		if (spec.frames <= 1) {
			return 0;
		}
		const int64_t clamped_ms = std::max<int64_t>(0, elapsed_ms);
		// frames > 1 here, so the walk steps are never 0; max(1, ...) keeps that visible to the compiler.
		if (spec.using_walking_group) {
			const int step_ms = std::max(1, CreatureWalkStepMs(spec.frames));
			return static_cast<int>((clamped_ms / step_ms) % spec.frames);
		}
		if (spec.has_explicit_durations) {
			return std::clamp(spec.idle_frame, 0, spec.frames - 1);
		}
		if (spec.animate_always) {
			const int step_ms = std::max(1, (1000 + spec.frames / 2) / spec.frames);
			return static_cast<int>((clamped_ms / step_ms) % spec.frames);
		}
		const int walk_phases = spec.frames > 2 ? spec.frames - 1 : 2;
		const int step_ms = std::max(1, CreatureWalkStepMs(walk_phases));
		const int64_t tick = clamped_ms / step_ms;
		if (spec.frames > 2) {
			return 1 + static_cast<int>(tick % walk_phases);
		}
		return static_cast<int>(tick % 2);
	}

	/// Milliseconds until the creature's next animation frame; 0 when static.
	[[nodiscard]] constexpr int CreatureAnimationDelayMs(const CreatureAnimationSpec& spec, int64_t elapsed_ms) noexcept {
		const int step_ms = CreatureAnimationStepMs(spec);
		if (step_ms <= 0) {
			return 0;
		}
		return NextFrameDelayMs(std::max<int64_t>(0, elapsed_ms), step_ms);
	}

	// Map creatures animate only inside the label/dynamic-pass LOD range; beyond
	// it they are a few pixels wide and stay baked, still, in the chunk VBOs.
	inline constexpr float kMapCreatureAnimationMaxZoom = 10.0f;

	/// Whether creatures animate in a view at this zoom: Show Creature Animation is on
	/// and the view is inside the LOD range. Drawing and pixel hit testing both use it.
	[[nodiscard]] constexpr bool AnimateCreaturesAtZoom(bool show_creature_animation, float zoom) noexcept {
		return show_creature_animation && zoom < kMapCreatureAnimationMaxZoom;
	}

	/// Whether a map creature is drawn every frame (animated) instead of being baked
	/// into its chunk: Show Creature Animation is on, the view is inside the LOD
	/// range and the creature's outfit or mount actually animates.
	[[nodiscard]] constexpr bool DrawCreatureDynamically(bool show_creature_animation, float zoom, int step_ms) noexcept {
		return AnimateCreaturesAtZoom(show_creature_animation, zoom) && step_ms > 0;
	}

	/// The shorter of two animation steps, ignoring 0 (static); 0 when both are static.
	[[nodiscard]] constexpr int ShortestStepMs(int a_ms, int b_ms) noexcept {
		if (a_ms <= 0) {
			return std::max(0, b_ms);
		}
		if (b_ms <= 0) {
			return a_ms;
		}
		return std::min(a_ms, b_ms);
	}

	/// Show Creature Animation when the settings file is read: the stored value, or
	/// for files written before the split of Show Animation, the old combined toggle.
	[[nodiscard]] constexpr bool CreatureAnimationSettingOnLoad(std::optional<bool> stored, bool legacy_show_animation) noexcept {
		return stored.value_or(legacy_show_animation);
	}

} // namespace rme::rendering::animation

#endif
