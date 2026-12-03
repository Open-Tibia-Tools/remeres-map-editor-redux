// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "rendering/core/creature_animation_sprite.h"

#include "rendering/core/game_sprite.h"

#include <algorithm>
#include <chrono>
#include <limits>

namespace rme::rendering::animation {

	int64_t ElapsedMs() {
		static const auto start = std::chrono::steady_clock::now();
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
	}

	CreatureAnimationTarget SelectCreatureAnimationSprite(const GameSprite& idle_sprite) noexcept {
		if (idle_sprite.frames <= 1) {
			if (const GameSprite* walking = idle_sprite.getWalkingGroup(); walking && walking->frames > 1) {
				return { walking, true };
			}
		}
		return { &idle_sprite, false };
	}

	CreatureAnimationSpec BuildCreatureSpec(const GameSprite& target_sprite, bool using_walking_group, int64_t elapsed_ms) noexcept {
		const bool has_explicit_durations = target_sprite.animation_data && !target_sprite.animation_data->durations.empty();
		const bool read_idle_timing = has_explicit_durations && !using_walking_group;
		constexpr auto max_step = static_cast<uint32_t>(std::numeric_limits<int>::max());
		return CreatureAnimationSpec {
			.frames = static_cast<int>(target_sprite.frames),
			.using_walking_group = using_walking_group,
			.animate_always = target_sprite.isAnimateAlways(),
			.has_explicit_durations = has_explicit_durations,
			.idle_frame = read_idle_timing && target_sprite.isAnimated() ? target_sprite.getAnimationFrame(elapsed_ms) : 0,
			.idle_step_ms = read_idle_timing ? static_cast<int>(std::min<uint32_t>(target_sprite.getFrameStepMs(), max_step)) : 0,
		};
	}

	int CreatureFrame(const GameSprite& target_sprite, bool using_walking_group, int64_t elapsed_ms) noexcept {
		return CreatureAnimationFrame(BuildCreatureSpec(target_sprite, using_walking_group, elapsed_ms), elapsed_ms);
	}

	int CreatureStepMs(const GameSprite& target_sprite, bool using_walking_group) noexcept {
		return CreatureAnimationStepMs(BuildCreatureSpec(target_sprite, using_walking_group, 0));
	}

	StandingCreatureSprite ResolveStandingCreatureSprite(GameSprite& idle_sprite, bool animate, int64_t elapsed_ms) noexcept {
		if (!animate) {
			return { &idle_sprite, false, 0 };
		}
		const bool walking_group = SelectCreatureAnimationSprite(idle_sprite).using_walking_group;
		GameSprite* const sprite = walking_group ? idle_sprite.getWalkingGroup() : &idle_sprite;
		return { sprite, walking_group, CreatureFrame(*sprite, walking_group, elapsed_ms) };
	}

	int OutfitAnimationStepMs(const GameSprite& idle_sprite, const GameSprite* mount_sprite) noexcept {
		const CreatureAnimationTarget body = SelectCreatureAnimationSprite(idle_sprite);
		int step = body.sprite ? CreatureStepMs(*body.sprite, body.using_walking_group) : 0;
		if (mount_sprite) {
			const CreatureAnimationTarget mount = SelectCreatureAnimationSprite(*mount_sprite);
			step = ShortestStepMs(step, mount.sprite ? CreatureStepMs(*mount.sprite, mount.using_walking_group) : 0);
		}
		return step;
	}

	int ItemCreatureAnimationStepMs(const GameSprite& item_sprite) noexcept
	{
		if (!item_sprite.isAnimated()) {
			return 0;
		}
		const uint32_t step = item_sprite.getFrameStepMs();
		if (step == 0) {
			return rme::rendering::ITEM_FRAME_DURATION;
		}
		return static_cast<int>(std::min<uint32_t>(step, static_cast<uint32_t>(std::numeric_limits<int>::max())));
	}

} // namespace rme::rendering::animation
