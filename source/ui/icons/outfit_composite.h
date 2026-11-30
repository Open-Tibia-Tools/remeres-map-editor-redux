// SPDX-License-Identifier: MIT
#ifndef RME_UI_ICONS_OUTFIT_COMPOSITE_H_
#define RME_UI_ICONS_OUTFIT_COMPOSITE_H_

#include "game/creature.h"
#include "ui/icons/sprite_frame_cache.h"

class GameSprite;
struct Outfit;

namespace rme::ui {

	// One creature outfit (body, worn addons and mount) composed into an RGBA
	// frame with a transparent background. Every UI view draws creatures from
	// it, through UiSpriteFactory: the NanoVG views directly, the wx icons on top
	// of their background.
	/// Composes the outfit facing `direction`. body_frame and mount_frame pick
	/// the animation frames (0 is the still pose); frames out of range fall back to 0.
	[[nodiscard]] SpriteFrame ComposeOutfit(GameSprite& sprite, const Outfit& outfit, Direction direction = SOUTH, int body_frame = 0, int mount_frame = 0);

	/// The mount sprite an outfit rides, or nullptr.
	[[nodiscard]] GameSprite* OutfitMountSprite(const Outfit& outfit);

} // namespace rme::ui

#endif
