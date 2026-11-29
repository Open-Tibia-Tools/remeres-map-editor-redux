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

	bool Enabled() {
		return g_settings.getBoolean(Config::SHOW_UI_TILE_ANIMATIONS);
	}

	int CurrentFrame(const GameSprite& sprite) {
		if (!Enabled() || !sprite.isAnimated()) {
			return 0;
		}
		return sprite.getAnimationFrame(ElapsedMs());
	}

	int RepaintDelayMs(const GameSprite& sprite) {
		if (!Enabled() || !sprite.isAnimated()) {
			return 0;
		}
		return NextFrameDelayMs(ElapsedMs(), sprite.getFrameStepMs());
	}

} // namespace rme::ui::animation
