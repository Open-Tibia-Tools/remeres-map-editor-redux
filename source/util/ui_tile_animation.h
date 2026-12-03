// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_UI_TILE_ANIMATION_H_
#define RME_UTIL_UI_TILE_ANIMATION_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>

#include "rendering/core/creature_animation_sprite.h"

class GameSprite;

// Animated items and creatures in UI views (palettes, item grids, lists,
// properties). Creatures share their rules and clock with the map and the
// In-Game Preview (rendering/core/creature_animation.h). Show > UI Tile
// Animation picks the mode: every cell, only the cell under the pointer
// (NanoVGCanvas::HoverAnimation) or none.
namespace rme::ui::animation {

	// Stored in Config::UI_TILE_ANIMATION_MODE.
	enum class Mode : int {
		Off = 0,
		OnHover = 1,
		Always = 2,
	};

	// Stored in Config::UI_SPRITE_FILTERING.
	enum class Filtering : int {
		Nearest = 0,
		Smooth = 1,
	};

	/// The mode a stored setting means; an unknown value means OnHover, the default.
	[[nodiscard]] constexpr Mode ModeFromSetting(int value) noexcept {
		switch (value) {
			case static_cast<int>(Mode::Off):
				return Mode::Off;
			case static_cast<int>(Mode::Always):
				return Mode::Always;
			default:
				return Mode::OnHover;
		}
	}

	/// The texture filtering mode a stored setting means; an unknown value defaults to Nearest.
	[[nodiscard]] constexpr Filtering FilteringFromSetting(int value) noexcept {
		return value == static_cast<int>(Filtering::Smooth) ? Filtering::Smooth : Filtering::Nearest;
	}

	// Frame pacing and creature rules live in rendering/core/creature_animation.h,
	// shared with the map and the In-Game Preview.
	using rme::rendering::animation::kMinRepaintDelayMs;
	using rme::rendering::animation::NextFrameDelayMs;

	/// A texture cache key for one frame. Frame 0 keeps the key, so still images
	/// share their entry with the frozen frame; other frames take bits 48 to 61,
	/// above sprite pointers and item keys and below the item key tag (bit 62).
	[[nodiscard]] constexpr uint64_t FrameCacheKey(uint64_t key, int frame) noexcept {
		if (frame <= 0) {
			return key;
		}
		return key ^ (static_cast<uint64_t>(frame & 0x3FFF) << 48);
	}

	// Texture cache size of one view: the base, plus one entry per frame of each
	// animated sprite it drew, up to a ceiling that bounds the memory it holds.
	inline constexpr std::size_t kTextureCacheBase = 1024;
	inline constexpr std::size_t kTextureCacheMax = 4096;

	/// Cache entries a view keeps after a paint that drew sprites with this many
	/// animation frames in all, so frames that come round again are still cached.
	[[nodiscard]] constexpr std::size_t TextureCacheLimit(std::size_t animated_frames) noexcept {
		return std::min(kTextureCacheMax, kTextureCacheBase + animated_frames);
	}

	// Each of the body and mount frames gets 7 of the 14 frame bits of a key.
	inline constexpr int kOutfitFrameLimit = 1 << 7;

	/// Whether both body and mount sprites fit inside the outfit frame key bits
	/// (allowing up to `kOutfitFrameLimit` frames, indices 0..127).
	[[nodiscard]] constexpr bool OutfitTargetFramesFit(int body_frames, int mount_frames) noexcept {
		return body_frames >= 0 && mount_frames >= 0
			&& body_frames <= kOutfitFrameLimit && mount_frames <= kOutfitFrameLimit;
	}

	/// The frame of an outfit (body and mount) as one FrameCacheKey frame, or
	/// nullopt when a frame does not fit; such an outfit is shown still.
	[[nodiscard]] constexpr std::optional<int> OutfitFrameToken(int body_frame, int mount_frame) noexcept {
		if (body_frame < 0 || mount_frame < 0 || body_frame >= kOutfitFrameLimit || mount_frame >= kOutfitFrameLimit) {
			return std::nullopt;
		}
		return body_frame | (mount_frame << 7);
	}

	/// The cache key of one outfit look from its parts (look type, colours, addons,
	/// mount): FNV-1a in bits 0 to 47, bit 63 set so it never meets sprite
	/// pointers or item keys; bits 48 to 62 stay free for the frame and item tag.
	[[nodiscard]] constexpr uint64_t OutfitCacheKey(std::initializer_list<int> parts) noexcept {
		uint64_t hash = 0xCBF29CE484222325ULL;
		for (const int part : parts) {
			auto value = static_cast<uint32_t>(part);
			for (int byte = 0; byte < 4; ++byte) {
				hash ^= value & 0xFFu;
				hash *= 0x100000001B3ULL;
				value >>= 8;
			}
		}
		return (1ULL << 63) | (hash & 0x0000'FFFF'FFFF'FFFFULL);
	}

	using rme::rendering::animation::CreatureAnimationDelayMs;
	using rme::rendering::animation::CreatureAnimationFrame;
	using rme::rendering::animation::CreatureAnimationSpec;
	using rme::rendering::animation::CreatureAnimationStepMs;
	using rme::rendering::animation::CreatureWalkStepMs;
	using rme::rendering::animation::kCreatureWalkStepMultiMs;
	using rme::rendering::animation::kCreatureWalkStepSlowMs;
	using CreatureUiTarget = rme::rendering::animation::CreatureAnimationTarget;

	/// Milliseconds since the first call, shared by every UI view, the map's creatures
	/// and the In-Game Preview so their animations stay in step.
	using rme::rendering::animation::ElapsedMs;

	/// The mode set in Show > UI Tile Animation.
	[[nodiscard]] Mode CurrentMode();

	/// The UI sprite texture filtering set in Preferences (Nearest vs Smooth).
	[[nodiscard]] Filtering CurrentFiltering();

	/// Convenience helper returning true when UI sprite textures use linear filtering.
	[[nodiscard]] bool UseSmoothUiSprites();

	/// The current frame of this sprite: 0 when it does not animate. The mode is
	/// the caller's to check.
	[[nodiscard]] int CurrentFrame(const GameSprite& sprite);

	/// Milliseconds until this sprite shows its next frame; 0 when it will not change.
	[[nodiscard]] int RepaintDelayMs(const GameSprite& sprite);

	/// Selects the group driving a creature outfit's animation: multi-frame Idle
	/// stays on Idle, whereas 1-frame Idle falls back to walking_group if animated.
	using rme::rendering::animation::SelectCreatureAnimationSprite;

	/// Resolves the current UI frame for a resolved creature sprite target.
	[[nodiscard]] int CreatureFrame(const GameSprite& target_sprite, bool using_walking_group);

	/// Milliseconds until the resolved creature sprite target changes frame; 0 when static.
	[[nodiscard]] int CreatureRepaintDelayMs(const GameSprite& target_sprite, bool using_walking_group);

} // namespace rme::ui::animation

#endif
