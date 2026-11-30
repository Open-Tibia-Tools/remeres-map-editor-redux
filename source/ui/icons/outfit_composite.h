// SPDX-License-Identifier: MIT
#ifndef RME_UI_ICONS_OUTFIT_COMPOSITE_H_
#define RME_UI_ICONS_OUTFIT_COMPOSITE_H_

#include "game/creature.h"

#include <cstdint>
#include <memory>

class GameSprite;
struct Outfit;

namespace rme::ui {

	// One creature outfit (body, worn addons and mount) composed into an RGBA
	// buffer with a transparent background. Every UI view draws creatures from
	// it: the NanoVG grids directly, the wx icons on top of their background.
	struct OutfitComposite {
		std::unique_ptr<uint8_t[]> rgba;
		int width = 0;
		int height = 0;
		// False when no pixel shows: the buffer is still there, fully transparent.
		bool visible = false;

		[[nodiscard]] explicit operator bool() const noexcept {
			return rgba && width > 0 && height > 0;
		}
	};

	/// Composes the outfit facing `direction`. body_frame and mount_frame pick
	/// the animation frames (0 is the still pose); frames out of range fall back to 0.
	[[nodiscard]] OutfitComposite ComposeOutfit(GameSprite& sprite, const Outfit& outfit, Direction direction = SOUTH, int body_frame = 0, int mount_frame = 0);

	/// The mount sprite an outfit rides, or nullptr.
	[[nodiscard]] GameSprite* OutfitMountSprite(const Outfit& outfit);

} // namespace rme::ui

#endif
