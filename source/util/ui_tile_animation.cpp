// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "util/ui_tile_animation.h"

#include "app/settings.h"
#include "rendering/core/game_sprite.h"

#include <chrono>

namespace rme::ui::animation {

	int64_t ElapsedMs() {
		static const auto start = std::chrono::steady_clock::now();
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
	}

	Mode CurrentMode() {
		return ModeFromSetting(g_settings.getInteger(Config::UI_TILE_ANIMATION_MODE));
	}

	Filtering CurrentFiltering() {
		return FilteringFromSetting(g_settings.getInteger(Config::UI_SPRITE_FILTERING));
	}

	bool UseSmoothUiSprites() {
		return CurrentFiltering() == Filtering::Smooth;
	}

	int CurrentFrame(const GameSprite& sprite) {
		if (!sprite.isAnimated()) {
			return 0;
		}
		return sprite.getAnimationFrame(ElapsedMs());
	}

	int RepaintDelayMs(const GameSprite& sprite) {
		if (!sprite.isAnimated()) {
			return 0;
		}
		return NextFrameDelayMs(ElapsedMs(), sprite.getFrameStepMs());
	}

	CreatureUiTarget SelectCreatureAnimationSprite(const GameSprite& idle_sprite) noexcept {
		if (idle_sprite.frames <= 1) {
			if (const GameSprite* walking = idle_sprite.getWalkingGroup(); walking && walking->frames > 1) {
				return { walking, true };
			}
		}
		return { &idle_sprite, false };
	}

	namespace {
		CreatureAnimationSpec BuildCreatureSpec(const GameSprite& target, bool using_walking_group) noexcept {
			const bool has_explicit_durations = target.animation_data && !target.animation_data->durations.empty();
			const bool read_idle_timing = has_explicit_durations && !using_walking_group;
			return CreatureAnimationSpec {
				.frames = static_cast<int>(target.frames),
				.using_walking_group = using_walking_group,
				.animate_always = target.isAnimateAlways(),
				.has_explicit_durations = has_explicit_durations,
				.idle_frame = read_idle_timing ? CurrentFrame(target) : 0,
				.idle_step_ms = read_idle_timing ? static_cast<int>(target.getFrameStepMs()) : 0,
			};
		}
	} // namespace

	int CreatureFrame(const GameSprite& target_sprite, bool using_walking_group) {
		return CreatureAnimationFrame(BuildCreatureSpec(target_sprite, using_walking_group), ElapsedMs());
	}

	int CreatureRepaintDelayMs(const GameSprite& target_sprite, bool using_walking_group) {
		return CreatureAnimationDelayMs(BuildCreatureSpec(target_sprite, using_walking_group), ElapsedMs());
	}

} // namespace rme::ui::animation
