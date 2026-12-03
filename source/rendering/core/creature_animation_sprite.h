// SPDX-License-Identifier: MIT
#ifndef RME_RENDERING_CORE_CREATURE_ANIMATION_SPRITE_H_
#define RME_RENDERING_CORE_CREATURE_ANIMATION_SPRITE_H_

#include <cstdint>

#include "rendering/core/creature_animation.h"

class GameSprite;

// Applies the pure rules of creature_animation.h to loaded outfit sprites. Used
// by the map (ChunkCacheManager, CreatureDrawer), the In-Game Preview and UI
// views, so every view picks the same frame group and frame for a creature.
namespace rme::rendering::animation {

	struct CreatureAnimationTarget {
		// The frame group that animates: the Idle sprite, or its walking group
		// (map drawers re-fetch it mutable with GameSprite::getWalkingGroup()).
		const GameSprite* sprite = nullptr;
		bool using_walking_group = false;
	};

	/// Milliseconds since the first call. One clock for creatures in every view, so they
	/// stay in step, and apart from the map's tile clock that Show Tile Animation pauses.
	[[nodiscard]] int64_t ElapsedMs();

	/// The group driving an outfit's animation: a multi-frame Idle stays on Idle, a
	/// one-frame Idle falls back to its walking group when that one animates.
	[[nodiscard]] CreatureAnimationTarget SelectCreatureAnimationSprite(const GameSprite& idle_sprite) noexcept;

	/// The rule inputs of a resolved target at `elapsed_ms`.
	[[nodiscard]] CreatureAnimationSpec BuildCreatureSpec(
		const GameSprite& target_sprite, bool using_walking_group, int64_t elapsed_ms
	) noexcept;

	/// The frame of a resolved target at `elapsed_ms`.
	[[nodiscard]] int CreatureFrame(const GameSprite& target_sprite, bool using_walking_group, int64_t elapsed_ms) noexcept;

	/// The step of a resolved target in ms; 0 when it does not animate.
	[[nodiscard]] int CreatureStepMs(const GameSprite& target_sprite, bool using_walking_group) noexcept;

	struct StandingCreatureSprite {
		GameSprite* sprite = nullptr;
		bool using_walking_group = false;
		int frame = 0;
	};

	/// The sprite and frame a standing outfit part (body or mount) shows: with `animate`
	/// (Show Creature Animation) the shared rules, otherwise the Idle sprite's frame 0.
	/// Drawing and pixel hit testing both use it, so clicks match what is drawn.
	[[nodiscard]] StandingCreatureSprite ResolveStandingCreatureSprite(GameSprite& idle_sprite, bool animate, int64_t elapsed_ms) noexcept;

	/// The step of an outfit (Idle sprite and optional mount) after group selection; 0 when still.
	[[nodiscard]] int OutfitAnimationStepMs(const GameSprite& idle_sprite, const GameSprite* mount_sprite) noexcept;

	/// The animation step in ms of an item-disguised creature (`outfit.lookItem != 0`); 0 when still.
	[[nodiscard]] int ItemCreatureAnimationStepMs(const GameSprite& item_sprite) noexcept;

} // namespace rme::rendering::animation

#endif
