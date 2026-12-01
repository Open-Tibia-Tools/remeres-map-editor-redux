// SPDX-License-Identifier: MIT
#ifndef RME_UI_ICONS_UI_SPRITE_FACTORY_H_
#define RME_UI_ICONS_UI_SPRITE_FACTORY_H_

#include "game/creature.h"
#include "ui/icons/sprite_frame_cache.h"

#include <cstdint>
#include <optional>

class GameSprite;
struct Outfit;

namespace rme::ui {

	// The one place UI frames of items, sprites and creature outfits are composed.
	// Frames are kept in one cache for the whole program, shared by every NanoVG
	// view and every wx icon, and dropped when the client graphics are unloaded.
	// Each view still makes its own GPU texture from a frame.
	//
	// A returned frame stays valid until the next call into the factory.
	class UiSpriteFactory {
	public:
		// Pixels of composed frames kept before the least recently used go.
		static constexpr std::size_t kByteBudget = 64u * 1024u * 1024u;

		/// Cache key of an item look (id and the pattern its subtype picks), frame 0.
		[[nodiscard]] static uint64_t ItemKey(uint32_t item_id, std::optional<uint16_t> subtype);
		/// Cache key of a sprite's plain look, frame 0.
		[[nodiscard]] static uint64_t SpriteKey(const GameSprite& sprite);
		/// Cache key of an outfit look facing `direction`, frame 0.
		[[nodiscard]] static uint64_t OutfitKey(
			const GameSprite& sprite, const Outfit& outfit, Direction direction, bool body_walking = false, bool mount_walking = false
		);

		/// An item as palettes show it: the pattern its subtype (or a representative
		/// stack) picks, hangables on their wall side.
		[[nodiscard]] static const SpriteFrame& Item(uint32_t item_id, std::optional<uint16_t> subtype, int frame);
		/// A sprite with the same pattern choice as its item.
		[[nodiscard]] static const SpriteFrame& GameSpriteFrame(GameSprite& sprite, int frame);
		/// A creature outfit (body, addons, mount) from base sprite `sprite`.
		/// Frames that do not fit a cache key show the still Idle pose.
		[[nodiscard]] static const SpriteFrame& OutfitFrame(
			GameSprite& sprite, const Outfit& outfit, Direction direction, int body_frame, int mount_frame,
			bool body_walking = false, bool mount_walking = false
		);

	private:
		[[nodiscard]] static SpriteFrameCache& Cache();
	};

} // namespace rme::ui

#endif
