// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "util/ui_tile_animation.h"

#include "app/settings.h"
#include "rendering/core/game_sprite.h"

namespace rme::ui::animation {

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

	int CreatureFrame(const GameSprite& target_sprite, bool using_walking_group) {
		return rme::rendering::animation::CreatureFrame(target_sprite, using_walking_group, ElapsedMs());
	}

	int CreatureRepaintDelayMs(const GameSprite& target_sprite, bool using_walking_group) {
		const int64_t elapsed_ms = ElapsedMs();
		return CreatureAnimationDelayMs(rme::rendering::animation::BuildCreatureSpec(target_sprite, using_walking_group, elapsed_ms), elapsed_ms);
	}

} // namespace rme::ui::animation
