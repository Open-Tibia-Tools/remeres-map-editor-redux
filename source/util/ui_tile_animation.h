// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_UI_TILE_ANIMATION_H_
#define RME_UTIL_UI_TILE_ANIMATION_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>

class GameSprite;

// Animated items and creatures in UI views (palettes, item grids, lists,
// properties), apart from the map's own animation clock. Show > UI Tile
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

	/// Millisecond step duration for a creature sprite in UI views; 0 when static.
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

	/// Resolves the UI animation frame of a creature matching OTClient walking/idle/animateAlways rules.
	[[nodiscard]] constexpr int CreatureAnimationFrame(const CreatureAnimationSpec& spec, int64_t elapsed_ms) noexcept {
		if (spec.frames <= 1) {
			return 0;
		}
		const int64_t clamped_ms = std::max<int64_t>(0, elapsed_ms);
		if (spec.using_walking_group) {
			const int step_ms = CreatureWalkStepMs(spec.frames);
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
		const int step_ms = CreatureWalkStepMs(walk_phases);
		const int64_t tick = clamped_ms / step_ms;
		if (spec.frames > 2) {
			return 1 + static_cast<int>(tick % walk_phases);
		}
		return static_cast<int>(tick % 2);
	}

	/// Milliseconds until the creature's next UI animation frame; 0 when static.
	[[nodiscard]] constexpr int CreatureAnimationDelayMs(const CreatureAnimationSpec& spec, int64_t elapsed_ms) noexcept {
		const int step_ms = CreatureAnimationStepMs(spec);
		if (step_ms <= 0) {
			return 0;
		}
		return NextFrameDelayMs(std::max<int64_t>(0, elapsed_ms), step_ms);
	}

	struct CreatureUiTarget {
		const GameSprite* sprite = nullptr;
		bool using_walking_group = false;
	};

	/// Milliseconds since the first call, shared by every UI view so their animations stay in step.
	[[nodiscard]] int64_t ElapsedMs();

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

	/// Selects the group driving a creature outfit's UI animation: multi-frame Idle
	/// stays on Idle, whereas 1-frame Idle falls back to walking_group if animated.
	[[nodiscard]] CreatureUiTarget SelectCreatureAnimationSprite(const GameSprite& idle_sprite) noexcept;

	/// Resolves the current UI frame for a resolved creature sprite target.
	[[nodiscard]] int CreatureFrame(const GameSprite& target_sprite, bool using_walking_group);

	/// Milliseconds until the resolved creature sprite target changes frame; 0 when static.
	[[nodiscard]] int CreatureRepaintDelayMs(const GameSprite& target_sprite, bool using_walking_group);

} // namespace rme::ui::animation

#endif
